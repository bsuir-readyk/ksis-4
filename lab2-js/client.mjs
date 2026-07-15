import fs from "node:fs";
import net from "node:net";
import path from "node:path";
import readline from "node:readline";
import { decode_file_payload, encode_file_payload } from "./shared/file_payload.mjs";
import { create_parser, encode_msg, MSG_FILE, MSG_TEXT } from "./shared/protocol.mjs";

// ── Args ────────────────────────────────────────────────────────────────────

const host = process.argv[2];
const port = parseInt(process.argv[3]);
if (!host || !port || port < 1 || port > 65535) {
  console.error("Usage: node client.mjs <server_ip> <port>");
  process.exit(1);
}

// ── Connect ─────────────────────────────────────────────────────────────────

const sock = net.createConnection({ host, port }, () => {
  console.log(`Connected to ${host}:${port}`);
  console.log("Commands: /file <path>, /quit\n");
});

sock.on("error", (err) => {
  console.error(`Connection error: ${err.message}`);
  process.exit(1);
});

sock.on("close", () => {
  console.log("Disconnected.");
  process.exit(0);
});

// ── Receive messages ────────────────────────────────────────────────────────

const feed = create_parser((type, payload) => {
  if (type === MSG_TEXT) {
    console.log(`>> ${payload.toString()}`);
  } else if (type === MSG_FILE) {
    const { name, data } = decode_file_payload(payload);
    fs.mkdirSync("__RECEIVED", { recursive: true });
    const out_path = path.join("__RECEIVED", path.basename(name));
    fs.writeFileSync(out_path, data);
    console.log(`Received file: ${name} (${data.length} bytes) -> ${out_path}`);
  }
});

sock.on("data", (chunk) => {
  try {
    feed(chunk);
  } catch {
    sock.destroy();
  }
});

// ── User input ──────────────────────────────────────────────────────────────

const rl = readline.createInterface({ input: process.stdin, output: process.stdout });

rl.on("line", (line) => {
  line = line.trim();
  if (!line) return;

  if (line === "/quit") {
    sock.end();
    rl.close();
    return;
  }

  if (line.startsWith("/file ")) {
    const file_path = line.slice(6).trim();
    try {
      const data = fs.readFileSync(file_path);
      const name = path.basename(file_path);
      const payload = encode_file_payload(name, data);
      sock.write(encode_msg(MSG_FILE, payload));
      console.log(`Sent file: ${path.basename(file_path)} (${data.length} bytes)`);
    } catch (err) {
      console.error(`Error: ${err.message}`);
    }
    return;
  }

  // Text message
  sock.write(encode_msg(MSG_TEXT, Buffer.from(line)));
});

rl.on("close", () => sock.end());
