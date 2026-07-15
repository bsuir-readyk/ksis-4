import net from "node:net";
import { decode_file_payload } from "./shared/file_payload.mjs";
import { create_parser, encode_msg, MSG_FILE, MSG_TEXT } from "./shared/protocol.mjs";

// ── Server ──────────────────────────────────────────────────────────────────

const port = parseInt(process.argv[2]);
if (!port || port < 1 || port > 65535) {
  console.error("Usage: node server.mjs <port>");
  process.exit(1);
}

const clients = new Set();

function broadcast(sender, raw_buf) {
  for (const c of clients) {
    if (c !== sender) c.write(raw_buf);
  }
}

function tag(sock) {
  return `${sock.remoteAddress}:${sock.remotePort}`;
}

// Check port availability by trying to bind
const probe = net.createServer();
probe.once("error", (err) => {
  if (err.code === "EADDRINUSE") {
    console.error(`Port ${port} is already in use.`);
    process.exit(1);
  }
  throw err;
});

probe.listen(port, () => {
  probe.close(() => {
    start_server();
  });
});

function start_server() {
  const server = net.createServer((sock) => {
    clients.add(sock);
    console.log(`[+] ${tag(sock)} connected (${clients.size} clients)`);

    const feed = create_parser((type, payload) => {
      if (type === MSG_TEXT) {
        console.log(`[${tag(sock)}] ${payload.toString()}`);
      } else if (type === MSG_FILE) {
        const { name, data } = decode_file_payload(payload);
        console.log(
          `[${tag(sock)}] sent file: ${name} (${data.length} bytes)`,
        );
      }
      broadcast(sock, encode_msg(type, payload));
    });

    sock.on("data", (chunk) => {
      try {
        feed(chunk);
      } catch {
        sock.destroy();
      }
    });

    sock.on("close", () => {
      clients.delete(sock);
      console.log(`[-] ${tag(sock)} disconnected`);
    });

    sock.on("error", () => {
      clients.delete(sock);
    });
  });

  server.on("error", (err) => {
    console.error(`Server error: ${err.message}`);
    process.exit(1);
  });

  server.listen(port, () => {
    console.log(`[server] Listening on port ${port}`);
  });
}
