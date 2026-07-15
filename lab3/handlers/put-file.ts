import fs from "node:fs/promises";
import type { H3Event } from "h3";
import { ensureParent, fileDetails, fileExists, json, readBody, routeFile } from "../shared.js";

export default async function putFile(event: H3Event) {
  const file = routeFile(event);
  const body = await readBody(event);
  const existed = await fileExists(file);

  await ensureParent(file);
  await fs.writeFile(file.storagePath, body);

  return json(existed ? 200 : 201, {
    ok: true,
    operation: "PUT",
    action: existed ? "overwritten" : "created",
    path: file.path,
    bytesWritten: body.length,
    file: await fileDetails(file),
  });
}
