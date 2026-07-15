import fs from "node:fs/promises";
import type { H3Event } from "h3";
import { routeFile, text } from "../shared.js";

export default async function getFile(event: H3Event) {
  const file = routeFile(event);

  try {
    const stat = await fs.stat(file.storagePath);
    if (!stat.isFile()) return text(403, "Path is not a file\n");
    const data = await fs.readFile(file.storagePath);
    return new Response(data, {
      status: 200,
      headers: { "content-type": "application/octet-stream", "content-length": String(data.length) },
    });
  } catch (err) {
    if ((err as NodeJS.ErrnoException).code === "ENOENT") return text(404, "File not found\n");
    throw err;
  }
}
