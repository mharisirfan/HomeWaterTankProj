from collections import deque
from datetime import datetime
import hmac
import math
from datetime import timezone
import json
import os
import threading
import time

from flask import Flask, jsonify, make_response, render_template, request, send_from_directory
from flask import session, redirect
import paho.mqtt.client as mqtt

app = Flask(__name__)
app.config.update(SESSION_COOKIE_SECURE=True, SESSION_COOKIE_SAMESITE="Strict", MAX_CONTENT_LENGTH=4096)

# Transport Configuration:
# - Default (Render cloud): Direct HTTPS POST from ESP32-C3 to POST /api/update (no MQTT broker needed!)
# - Optional (local/broker): Set MQTT_BROKER env var to also subscribe via MQTT
MQTT_BROKER = os.getenv("MQTT_BROKER", "").strip()
MQTT_PORT = int(os.getenv("MQTT_PORT", "1883"))
MQTT_TOPIC = os.getenv("MQTT_TOPIC", "water_tank/status").strip()
MQTT_USERNAME = os.getenv("MQTT_USERNAME", "").strip()
MQTT_PASSWORD = os.getenv("MQTT_PASSWORD", "")
MQTT_TLS = os.getenv("MQTT_TLS", "false").strip().lower() in ("1", "true", "yes")
API_KEY = os.getenv("API_KEY", "").strip()
SENSOR_STALE_SECONDS = int(os.getenv("SENSOR_STALE_SECONDS", "30"))

VIEWER_KEY = os.getenv("VIEWER_KEY", "").strip()
if os.getenv("RENDER") and (not API_KEY or not VIEWER_KEY or VIEWER_KEY == API_KEY):
    raise RuntimeError("Set distinct API_KEY and VIEWER_KEY for Render")
app.secret_key = hmac.digest(VIEWER_KEY.encode(), b"tank-session-v1", "sha256") if VIEWER_KEY else None


@app.before_request
def require_viewer():
    if request.endpoint in ("index", "get_status", "get_history") and VIEWER_KEY and not session.get("viewer"):
        if request.endpoint == "index":
            return render_template("login.html", failed=False)
        return jsonify(error="Sign in required"), 401


@app.post("/login")
def login():
    supplied = request.form.get("key", "").encode()
    if VIEWER_KEY and hmac.compare_digest(supplied, VIEWER_KEY.encode()):
        session.clear()
        session.permanent = True
        session["viewer"] = True
        return redirect("/", code=303)
    return render_template("login.html", failed=True), 401


@app.after_request
def no_cache(response):
    if request.path in ("/", "/login") or request.path.startswith("/api/"):
        response.headers["Cache-Control"] = "no-store"
    return response


# Storage for latest data and rolling history
latest_data = {
    "waterLevel": 0,
    "distance": 0.0,
    "waterHeight": 0.0,
    "status": "UNKNOWN",
    "redSensorConfirmed": "NO_WATER",
    "motor": "OFF",
    "timestamp": None,
    "connected": not bool(MQTT_BROKER),
    "mode": "mqtt" if MQTT_BROKER else "http",
    "updateCount": 0
}
last_message_monotonic = None
history = deque(maxlen=120)

data_lock = threading.Lock()
_mqtt_started = False
_mqtt_start_lock = threading.Lock()

CONNECT_RC_REASONS = {
    1: "incorrect protocol version",
    2: "invalid client identifier",
    3: "server unavailable",
    4: "bad username or password",
    5: "not authorized"
}


def record_sensor_payload(payload):
    """Store a validated sensor reading from either HTTP POST or MQTT"""
    global last_message_monotonic
    now_iso = datetime.now(timezone.utc).isoformat(timespec="milliseconds")

    if not isinstance(payload, dict) or not all(k in payload for k in ("level", "distance_cm", "water_height_cm")):
        raise ValueError("Missing reading")
    if any(type(payload[k]) not in (int, float) or not math.isfinite(payload[k])
           for k in ("level", "distance_cm", "water_height_cm")):
        raise ValueError("Expected finite sensor numbers")
    level = int(round(payload["level"]))
    level = max(0, min(100, level))
    distance = float(payload.get("distance_cm", 0.0))
    water_height = float(payload.get("water_height_cm", 0.0))
    status = str(payload.get("status", "UNKNOWN"))
    red_sensor = str(payload.get("red_sensor_confirmed", "NO_WATER"))
    motor = str(payload.get("motor", "OFF"))

    with data_lock:
        latest_data.update({
            "waterLevel": level,
            "distance": distance,
            "waterHeight": water_height,
            "status": status,
            "redSensorConfirmed": red_sensor,
            "motor": motor,
            "timestamp": now_iso,
            "updateCount": latest_data["updateCount"] + 1
        })
        if not MQTT_BROKER:
            latest_data["connected"] = True
        last_message_monotonic = time.monotonic()
        if status == "SENSOR_ERROR":
            return
        history.append({
            "level": level,
            "distance": distance,
            "waterHeight": water_height,
            "status": status,
            "timestamp": now_iso
        })

    print(
        f"✓ Updated: Level={level}%, Distance={distance:.2f}cm, Status={status}, Motor={motor}",
        flush=True
    )


def on_connect(client, userdata, flags, rc):
    """MQTT connection callback"""
    if rc == 0:
        print(f"✓ Connected to MQTT broker at {MQTT_BROKER}:{MQTT_PORT} (TLS={MQTT_TLS})", flush=True)
        with data_lock:
            latest_data["connected"] = True
        client.subscribe(MQTT_TOPIC)
    else:
        reason = CONNECT_RC_REASONS.get(rc, f"code {rc}")
        print(f"✗ MQTT connection refused: {reason} (rc={rc})", flush=True)
        with data_lock:
            latest_data["connected"] = False


def on_disconnect(client, userdata, rc):
    """MQTT disconnection callback"""
    with data_lock:
        latest_data["connected"] = False
    if rc != 0:
        print(f"✗ Unexpected MQTT disconnection (rc={rc})", flush=True)


def on_message(client, userdata, msg):
    """MQTT message callback"""
    try:
        payload = json.loads(msg.payload.decode())
        record_sensor_payload(payload)
    except json.JSONDecodeError:
        print(f"✗ Failed to decode message: {msg.payload}", flush=True)
    except Exception as e:
        print(f"✗ Error processing message: {e}", flush=True)


def mqtt_thread():
    """Optional MQTT client running continuously in a background thread"""
    client_id = f"water-tank-dashboard-{os.getpid()}-{int(time.time()) % 10000}"
    if hasattr(mqtt, "CallbackAPIVersion"):
        client = mqtt.Client(mqtt.CallbackAPIVersion.VERSION1, client_id=client_id)
    else:
        client = mqtt.Client(client_id=client_id)

    if MQTT_USERNAME:
        client.username_pw_set(MQTT_USERNAME, MQTT_PASSWORD)
    if MQTT_TLS:
        client.tls_set()

    client.on_connect = on_connect
    client.on_disconnect = on_disconnect
    client.on_message = on_message

    while True:
        try:
            print(f"Connecting to MQTT broker at {MQTT_BROKER}:{MQTT_PORT} (TLS={MQTT_TLS})...", flush=True)
            client.connect(MQTT_BROKER, MQTT_PORT, keepalive=60)
            client.loop_forever()
        except Exception as e:
            print(f"✗ MQTT connection error: {e} (retrying in 5s)", flush=True)
            with data_lock:
                latest_data["connected"] = False
            time.sleep(5)


def start_mqtt_background():
    """Start MQTT listener only when MQTT_BROKER is configured"""
    global _mqtt_started
    if not MQTT_BROKER:
        print("✓ Running in Direct HTTPS mode (POST /api/update)", flush=True)
        return
    with _mqtt_start_lock:
        if _mqtt_started:
            return
        _mqtt_started = True
        thread = threading.Thread(target=mqtt_thread, daemon=True)
        thread.start()


@app.route('/')
def index():
    """Serve dashboard PWA"""
    connection_label = f"MQTT ({MQTT_BROKER}:{MQTT_PORT})" if MQTT_BROKER else "Direct HTTPS (/api/update)"
    return render_template(
        'index.html',
        connection_label=connection_label,
        show_motor=bool(MQTT_BROKER),
        mqtt_topic=MQTT_TOPIC if MQTT_BROKER else "/api/update"
    )


@app.route('/manifest.json')
def manifest():
    """Serve Web App Manifest at root scope for iOS/Android PWA install"""
    return send_from_directory(
        os.path.join(app.root_path, 'static'),
        'manifest.json',
        mimetype='application/manifest+json'
    )


@app.route('/sw.js')
def service_worker():
    """Serve Service Worker at root scope"""
    response = make_response(
        send_from_directory(
            os.path.join(app.root_path, 'static'),
            'sw.js',
            mimetype='application/javascript'
        )
    )
    response.headers['Service-Worker-Allowed'] = '/'
    response.headers['Cache-Control'] = 'no-cache'
    return response


@app.route('/health')
def health():
    """Health check endpoint for Render"""
    with data_lock:
        return jsonify({
            "ok": True,
            "mode": latest_data["mode"],
            "hasData": latest_data["timestamp"] is not None
        })


@app.route('/api/update', methods=['POST'])
def update_reading():
    """Receive live sensor readings directly from ESP32-C3 via HTTPS POST"""
    if API_KEY:
        provided = request.headers.get("X-API-Key", "")
        if not hmac.compare_digest(provided.encode(), API_KEY.encode()):
            return jsonify({"ok": False, "error": "Unauthorized"}), 401

    payload = request.get_json(silent=True)
    if not isinstance(payload, dict):
        return jsonify({"ok": False, "error": "Invalid JSON body"}), 400

    try:
        record_sensor_payload(payload)
    except (TypeError, ValueError, OverflowError) as e:
        return jsonify({"ok": False, "error": f"Invalid field value: {e}"}), 400

    return jsonify({"ok": True}), 200


@app.route('/api/status')
def get_status():
    """API endpoint for current status"""
    with data_lock:
        data = dict(latest_data)
        if last_message_monotonic is None:
            data["lastUpdateAgeSec"] = None
            data["sensorOnline"] = False
        else:
            age = max(0, int(time.monotonic() - last_message_monotonic))
            data["lastUpdateAgeSec"] = age
            data["sensorOnline"] = data["connected"] and age <= SENSOR_STALE_SECONDS
        return jsonify(data)


@app.route('/api/history')
def get_history():
    """API endpoint for recent rolling sensor history"""
    with data_lock:
        return jsonify({"history": list(history)})


# Start optional MQTT listener when imported by Gunicorn (Render) or run directly
start_mqtt_background()

if __name__ == '__main__':
    port = int(os.getenv("PORT", "5000"))
    print(f"\n🚀 Dashboard PWA running at http://localhost:{port}")
    app.run(debug=False, host='0.0.0.0', port=port)
