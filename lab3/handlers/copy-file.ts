import fs from "node:fs/promises";
import type { H3Event } from "h3";
import { destinationFile, ensureParent, fileDetails, json, routeFile, text } from "../shared.js";

export default async function copyFile(event: H3Event) {
  const source = routeFile(event);
  const destination = destinationFile(event);

  await ensureParent(destination);
  try {
    await fs.copyFile(source.storagePath, destination.storagePath);
    const file = await fileDetails(destination);
    return json(201, {
      ok: true,
      operation: "COPY",
      action: "copied",
      source: source.path,
      destination: destination.path,
      bytesCopied: file.bytes,
      file,
    });
  } catch (err) {
    if ((err as NodeJS.ErrnoException).code === "ENOENT") return text(404, "Source file not found\n");
    throw err;
  }
}
