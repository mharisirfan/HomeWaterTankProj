import os
import unittest
from unittest.mock import patch

os.environ.update(API_KEY="test-device", VIEWER_KEY="test-viewer", MQTT_BROKER="")
import app


class PhoneTest(unittest.TestCase):
    def test_device_and_viewer(self):
        device = app.app.test_client()
        phone = app.app.test_client()
        headers = {"X-API-Key": "test-device"}
        reading = dict(level=65, distance_cm=72, water_height_cm=78, status="NORMAL")
        self.assertEqual(device.post("/api/update", json=reading).status_code, 401)
        self.assertEqual(device.post("/api/update", headers=headers, json={}).status_code, 400)
        self.assertEqual(phone.post("/login", data={"key": "test-device"}).status_code, 401)
        self.assertEqual(phone.post("/login", data={"key": "test-viewer"}).status_code, 303)
        self.assertEqual(phone.post("/api/update", json=reading).status_code, 401)
        for path in ("/api/status", "/api/history"):
            self.assertEqual(device.get(path).status_code, 401)
        self.assertEqual(device.post("/api/update", json=reading, headers=headers).status_code, 200)
        data = phone.get("/api/status").json
        self.assertEqual(data["waterLevel"], 65)
        self.assertTrue(data["sensorOnline"])
        with patch.object(app, "last_message_monotonic", app.time.monotonic() - 31):
            self.assertFalse(phone.get("/api/status").json["sensorOnline"])
        reading.update(status="SENSOR_ERROR", level=0)
        device.post("/api/update", json=reading, headers=headers)
        self.assertEqual(phone.get("/api/status").json["status"], "SENSOR_ERROR")
        self.assertEqual([x["level"] for x in phone.get("/api/history").json["history"]], [65])
