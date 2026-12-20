// Run with node test_phone_ui.cjs in dashboard/
const assert = require('node:assert/strict');
const vm = require('node:vm');
const nodes = {};
const document = {
    addEventListener() {},
    getElementById(id) {
        if (['motor-value','red-sensor-value','red-sensor-tile'].includes(id)) return null;
        return nodes[id] ||= {style: {}, classList: {add(){}, remove(){}}};
    }
};
const ui = vm.createContext({document,window:document});
vm.runInContext(require('node:fs').readFileSync('static/js/app.js', 'utf8'), ui);
const valid = {connected:true, sensorOnline:true, timestamp:'2026-12-21T12:00:00Z',
    status:'NORMAL', waterLevel:65, waterHeight:78, distance:72, lastUpdateAgeSec:1};
for (const [payload, expected] of [
    [{connected:true}, '—'], [valid, '65%'],
    [{...valid, status:'SENSOR_ERROR',waterLevel:0}, '—'],
    [{...valid, sensorOnline:false,lastUpdateAgeSec:31}, '—'],
    [{connected:false}, '—'], [valid,'65%'], [{...valid,waterLevel:0},'0%']
]) {
    ui.updateDashboard(payload);
    assert.equal(nodes['water-level'].textContent, expected);
    assert.equal(nodes['distance-value'].textContent, expected === '—' ? '—' : '72.0 cm');
}
