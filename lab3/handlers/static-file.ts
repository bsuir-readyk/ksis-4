import fs from "node:fs/promises";
import type { H3Event } from "h3";
import { contentType, publicPath, text } from "../shared.js";

export default async function staticFile(event: H3Event) {
  const filePath = publicPath(new URL(event.req.url).pathname);
  if (!filePath) return text(400, "Invalid path\n");

  try {
    const stat = await fs.stat(filePath);
    if (!stat.isFile()) return text(404, "Not found\n");
    const data = await fs.readFile(filePath);
    return new Response(data, {
      status: 200,
      headers: { "content-type": contentType(filePath), "content-length": String(data.length) },
    });
  } catch (err) {
    if ((err as NodeJS.ErrnoException).code === "ENOENT") return text(404, "Not found\n");
    throw err;
  }
}
