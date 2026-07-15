#!/usr/bin/env tsx
import fs from "node:fs/promises";
import { H3, serve } from "h3";
import copyFile from "./handlers/copy-file.js";
import deleteFile from "./handlers/delete-file.js";
import getFile from "./handlers/get-file.js";
import moveFile from "./handlers/move-file.js";
import postFile from "./handlers/post-file.js";
import putFile from "./handlers/put-file.js";
import staticFile from "./handlers/static-file.js";
import { API_ROUTE, port, storageRoot, text, withErrors } from "./shared.js";

await fs.mkdir(storageRoot, { recursive: true });

const copyMethod = "COPY" as Parameters<H3["on"]>[0];
const moveMethod = "MOVE" as Parameters<H3["on"]>[0];

const app = new H3()
  .get(API_ROUTE, withErrors(getFile))
  .put(API_ROUTE, withErrors(putFile))
  .post(API_ROUTE, withErrors(postFile))
  .delete(API_ROUTE, withErrors(deleteFile))
  .on(copyMethod, API_ROUTE, withErrors(copyFile))
  .on(moveMethod, API_ROUTE, withErrors(moveFile))
  .all(API_ROUTE, () => text(405, "Unsupported method\n"))
  .get("/", withErrors(staticFile))
  .get("/**", withErrors(staticFile));

serve(app, { port });

console.log(`Lab 3 HTTP file storage: http://localhost:${port}`);
console.log(`Storage directory: ${storageRoot}`);
