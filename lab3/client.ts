#!/usr/bin/env tsx
import fs from "node:fs/promises";

function usage() {
  console.error(`Usage:
  pnpm client <host> <port> GET    <path>
  pnpm client <host> <port> PUT    <path> <local_file>
  pnpm client <host> <port> POST   <path> <local_file>
  pnpm client <host> <port> DELETE <path>
  pnpm client <host> <port> COPY   <src_path> <dst_path>
  pnpm client <host> <port> MOVE   <src_path> <dst_path>`);
}

function normalizeRemotePath(value: string) {
  return value.startsWith("/") ? value : `/${value}`;
}

async function main() {
  const [host, port, methodRaw, remotePath, extra] = process.argv.slice(2);
  const method = methodRaw?.toUpperCase();

  if (!host || !port || !method || !remotePath) {
    usage();
    process.exit(1);
  }

  const headers: Record<string, string> = {};
  const options: RequestInit = { method, headers };

  if (method === "PUT" || method === "POST") {
    if (!extra) {
      console.error(`${method} requires a local file`);
      process.exit(1);
    }
    options.body = new Uint8Array(await fs.readFile(extra));
  } else if (method === "COPY" || method === "MOVE") {
    if (!extra) {
      console.error(`${method} requires a destination path`);
      process.exit(1);
    }
    headers.Destination = normalizeRemotePath(extra);
  } else if (method !== "GET" && method !== "DELETE") {
    console.error(`Unsupported method: ${method}`);
    process.exit(1);
  }

  const url = `http://${host}:${port}/api/v1/files${normalizeRemotePath(remotePath)}`;
  const response = await fetch(url, options);
  const body = Buffer.from(await response.arrayBuffer());

  console.log(`HTTP ${response.status} ${response.statusText}`);
  for (const [name, value] of response.headers) console.log(`${name}: ${value}`);
  console.log();
  process.stdout.write(body);
}

main().catch((err) => {
  console.error((err as Error).message);
  process.exit(1);
});
