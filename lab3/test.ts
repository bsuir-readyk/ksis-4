import assert from "node:assert/strict";
import { spawn } from "node:child_process";
import { createServer } from "node:net";
import fs from "node:fs/promises";
import os from "node:os";
import path from "node:path";
import { test } from "node:test";
import { fileURLToPath } from "node:url";

const __dirname = path.dirname(fileURLToPath(import.meta.url));

function freePort() {
  return new Promise<number>((resolve, reject) => {
    const server = createServer();
    server.once("error", reject);
    server.listen(0, "127.0.0.1", () => {
      const address = server.address();
      if (!address || typeof address === "string") {
        reject(new Error("port was not allocated"));
        return;
      }
      server.close(() => resolve(address.port));
    });
  });
}

async function waitForServer(baseUrl: string) {
  const started = Date.now();
  while (Date.now() - started < 3000) {
    try {
      await fetch(baseUrl);
      return;
    } catch {
      await new Promise((resolve) => setTimeout(resolve, 50));
    }
  }
  throw new Error("server did not start");
}

test("Lab 3 REST file storage methods", async () => {
  const port = await freePort();
  const storageDir = await fs.mkdtemp(path.join(os.tmpdir(), "ksis-lab3-"));
  const baseUrl = `http://127.0.0.1:${port}`;
  const server = spawn(process.execPath, ["--import", "tsx", path.join(__dirname, "server.ts"), String(port), storageDir], {
    cwd: __dirname,
    stdio: "ignore",
  });

  try {
    await waitForServer(baseUrl);

    let response = await fetch(baseUrl);
    assert.equal(response.status, 200);
    assert.match(await response.text(), /Send request/);

    const request = (method: string, filePath: string, options: RequestInit = {}) => {
      return fetch(`${baseUrl}/api/v1/files${filePath}`, { method, ...options });
    };

    response = await request("PUT", "/a.txt", { body: "hello" });
    assert.equal(response.status, 201);
    let details = await response.json();
    assert.equal(details.action, "created");
    assert.equal(details.file.content, "hello");

    response = await request("GET", "/a.txt");
    assert.equal(response.status, 200);
    assert.equal(await response.text(), "hello");

    response = await request("POST", "/a.txt", { body: " world" });
    assert.equal(response.status, 200);
    details = await response.json();
    assert.equal(details.action, "appended");
    assert.equal(details.file.content, "hello world");

    response = await request("GET", "/a.txt");
    assert.equal(await response.text(), "hello world");

    response = await request("PUT", "/a.txt", { body: "new" });
    assert.equal(response.status, 200);

    response = await request("COPY", "/a.txt", { headers: { Destination: "/b.txt" } });
    assert.equal(response.status, 201);
    details = await response.json();
    assert.equal(details.destination, "/b.txt");
    assert.equal(details.file.content, "new");

    response = await request("MOVE", "/b.txt", { headers: { Destination: "/c.txt" } });
    assert.equal(response.status, 200);
    details = await response.json();
    assert.equal(details.sourceRemoved, true);
    assert.equal(details.file.content, "new");

    response = await request("GET", "/c.txt");
    assert.equal(await response.text(), "new");

    response = await request("DELETE", "/a.txt");
    assert.equal(response.status, 200);
    details = await response.json();
    assert.equal(details.fileRemoved, true);

    response = await request("GET", "/a.txt");
    assert.equal(response.status, 404);

    response = await request("GET", "/%2e%2e%2fsecret.txt");
    assert.equal(response.status, 400);
  } finally {
    server.kill("SIGTERM");
    await fs.rm(storageDir, { recursive: true, force: true });
  }
});
