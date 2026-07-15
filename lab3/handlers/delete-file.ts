import fs from "node:fs/promises";
import type { H3Event } from "h3";
import { json, routeFile, text } from "../shared.js";

export default async function deleteFile(event: H3Event) {
  const file = routeFile(event);

  try {
    await fs.unlink(file.storagePath);
    return json(200, { ok: true, operation: "DELETE", action: "deleted", path: file.path, fileRemoved: true });
  } catch (err) {
    if ((err as NodeJS.ErrnoException).code === "ENOENT") return text(404, "File not found\n");
    throw err;
  }
}
