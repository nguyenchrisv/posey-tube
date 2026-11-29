// Bay Board's real PoseyClient against a fake of the #12 firmware contract.
// Run with BAY_BOARD_REPO=/path/to/bay-board node --test <this file>.
import { test, before, after } from "node:test";
import assert from "node:assert/strict";
import { createServer } from "node:http";
import { join } from "node:path";
import { pathToFileURL } from "node:url";

const bayBoardRepo = process.env.BAY_BOARD_REPO;
assert.ok(bayBoardRepo, "BAY_BOARD_REPO must point to a Bay Board checkout");
const { PoseyClient } = await import(pathToFileURL(
  join(bayBoardRepo, "src/services/posey.js"),
));

const names = Array.from({ length: 4 }, (_, i) => `key${i + 1}`);
let pins;
let toggles;
let version;
let server;
let client;

function pin(index, input) {
  const name = `${names[index]}_${input ? "sw" : "led"}`;
  return {
    name, label: name, direction: input ? "in" : "out",
    on: false, enabled: true, since: "2026-11-28T00:00:00Z",
  };
}
function toggle(index) {
  return {
    name: names[index], label: names[index], value: false,
    since: "2026-11-28T00:00:00Z", flips: 0, source: "api", pressed: false,
  };
}
function send(res, status, value) {
  res.writeHead(status, { "Content-Type": "application/json" });
  res.end(JSON.stringify(value));
}

before(async () => {
  pins = Array.from({ length: 4 }, (_, i) => [pin(i, true), pin(i, false)]).flat();
  toggles = Array.from({ length: 4 }, (_, i) => toggle(i));
  version = 1;
  server = createServer(async (req, res) => {
    const path = new URL(req.url, "http://localhost").pathname;
    if (req.method === "GET" && path === "/health") {
      return send(res, 200, { ok: true, version: "0.2.0" });
    }
    if (req.headers.authorization !== "Bearer test-token") {
      return send(res, 401, { error: "Unauthorized" });
    }
    if (req.method === "GET" && path === "/pins") return send(res, 200, { pins });
    if (req.method === "GET" && path === "/toggles") {
      return send(res, 200, { version, toggles });
    }
    if (req.method === "POST" && path === "/all-off") {
      return send(res, 200, { ok: true });
    }
    const parts = path.split("/").filter(Boolean);
    if (parts.length !== 2 || !["pins", "toggles"].includes(parts[0])) {
      return send(res, 404, { error: "Not found" });
    }
    const index = names.indexOf(parts[1].replace(/_(sw|led)$/, ""));
    if (index < 0) return send(res, 404, { error: "Not found" });
    if (req.method === "GET" && parts[0] === "toggles" && parts[1] === names[index]) {
      return send(res, 200, toggles[index]);
    }
    if (req.method === "GET" && parts[0] === "pins") {
      const found = pins.find((p) => p.name === parts[1]);
      return found ? send(res, 200, found) : send(res, 404, { error: "Pin not found" });
    }
    if (req.method !== "POST") return send(res, 404, { error: "Not found" });
    let text = "";
    for await (const chunk of req) text += chunk;
    const body = JSON.parse(text);
    if (parts[0] === "toggles" && parts[1] === names[index]) {
      if (body.flip === true) {
        toggles[index].value = !toggles[index].value;
        toggles[index].flips += 1;
      } else if (typeof body.value === "boolean") {
        toggles[index].value = body.value;
      } else {
        return send(res, 422, { error: "Expected flip or value" });
      }
      toggles[index].source = "api";
      version += 1;
      return send(res, 200, toggles[index]);
    }
    const found = pins.find((p) => p.name === parts[1]);
    if (!found) return send(res, 404, { error: "Pin not found" });
    if (body.on !== undefined || body.pulse_ms !== undefined) {
      return send(res, 409, { error: "Direct indicator writes are disabled" });
    }
    if (typeof body.enabled !== "boolean") {
      return send(res, 422, { error: "Expected enabled" });
    }
    found.enabled = body.enabled;
    return send(res, 200, found);
  });
  await new Promise((resolve) => server.listen(0, "127.0.0.1", resolve));
  client = new PoseyClient(`http://127.0.0.1:${server.address().port}`, "test-token");
});
after(() => server?.close());

test("Firmware preserves the Pi pins envelope and six-field pin shape", async () => {
  const result = await client.request("GET", "/pins");
  assert.equal(result.pins.length, 8);
  for (const p of result.pins) {
    assert.deepEqual(Object.keys(p).sort(),
      ["direction", "enabled", "label", "name", "on", "since"]);
  }
  const single = await client.request("GET", "/pins/key4_sw");
  assert.equal(single.direction, "in");
  // Bay Board main's listPins()/getPin() currently expect a bare array, unlike
  // both the Pi and firmware. Bay Board #35 must unwrap `result.pins`; do not
  // weaken this firmware/Pi compatibility assertion to hide that client bug.
});

test("Bay Board pin-enable writes work", async () => {
  const result = await client.setPin("key1_sw", { enabled: false });
  assert.equal(result.enabled, false);
  assert.equal(result.name, "key1_sw");
});

test("Bay Board receives firmware 409 for direct indicator writes", async () => {
  await assert.rejects(client.setPin("key1_led", { on: true }), (error) => {
    assert.equal(error.status, 409);
    return true;
  });
});

test("Bay Board client parses firmware toggles and flip responses", async () => {
  const beforeFlip = await client.request("GET", "/toggles");
  assert.equal(beforeFlip.toggles.length, 4);
  assert.deepEqual(Object.keys(beforeFlip.toggles[0]).sort(),
    ["flips", "label", "name", "pressed", "since", "source", "value"]);
  const result = await client.request("POST", "/toggles/key1", { flip: true });
  assert.equal(result.value, true);
  assert.equal(result.flips, 1);
  assert.equal(result.source, "api");
  const afterFlip = await client.request("GET", "/toggles");
  assert.equal(afterFlip.version, beforeFlip.version + 1);
});
