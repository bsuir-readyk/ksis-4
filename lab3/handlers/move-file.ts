import fs from "node:fs/promises";
import type { H3Event } from "h3";
import { destinationFile, ensureParent, fileDetails, json, routeFile, text } from "../shared.js";

export default async function moveFile(event: H3Event) {
  const source = routeFile(event);
  const destination = destinationFile(event);

  await ensureParent(destination);
  try {
    await fs.rename(source.storagePath, destination.storagePath);
    const file = await fileDetails(destination);
    return json(200, {
      ok: true,
      operation: "MOVE",
      action: "moved",
      source: source.path,
      destination: destination.path,
      sourceRemoved: true,
      bytesMoved: file.bytes,
      file,
    });
  } catch (err) {
    if ((err as NodeJS.ErrnoException).code === "ENOENT") return text(404, "Source file not found\n");
    throw err;
  }
}
