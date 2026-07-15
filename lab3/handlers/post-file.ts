import fs from "node:fs/promises";
import type { H3Event } from "h3";
import { ensureParent, fileDetails, fileExists, json, readBody, routeFile } from "../shared.js";

export default async function postFile(event: H3Event) {
  const file = routeFile(event);
  const body = await readBody(event);
  const existed = await fileExists(file);

  await ensureParent(file);
  await fs.appendFile(file.storagePath, body);

  return json(200, {
    ok: true,
    operation: "POST",
    action: existed ? "appended" : "created and appended",
    path: file.path,
    bytesAppended: body.length,
    file: await fileDetails(file),
  });
}
