import fs from "node:fs/promises";
import path from "node:path";
import { fileURLToPath } from "node:url";
import type { H3Event } from "h3";

export const API_PREFIX = "/api/v1/files";
export const API_ROUTE = `${API_PREFIX}/**`;

const MAX_BODY_BYTES = 50 * 1024 * 1024;
const __dirname = path.dirname(fileURLToPath(import.meta.url));
const args = process.argv.slice(2);
if (args[0] === "--") args.shift();

type HttpError = Error & { status?: number };
export type FileRef = { path: string; storagePath: string };
export type Handler = (event: H3Event) => Promise<Response> | Response;

function parsePort(value: string | undefined) {
  const port = Number(value ?? process.env.PORT ?? "8080");
  return Number.isInteger(port) && port > 0 && port <= 65535 ? port : null;
}

const parsedPort = parsePort(args[0]);
if (!parsedPort) {
  console.error("Usage: pnpm start [port] [storage_dir]");
  process.exit(1);
}

export const port: number = parsedPort;

export const storageRoot = path.resolve(args[1] ?? "storage");
export const publicDir = path.join(__dirname, "public");

export function httpError(status: number, message: string): HttpError {
  const err = new Error(message) as HttpError;
  err.status = status;
  return err;
}

export function text(status: number, body: string) {
  return new Response(body, {
    status,
    headers: { "content-type": "text/plain; charset=utf-8" },
  });
}

export function json(status: number, body: unknown) {
  return new Response(JSON.stringify(body, null, 2), {
    status,
    headers: { "content-type": "application/json; charset=utf-8" },
  });
}

export function withErrors(handler: Handler) {
  return async (event: H3Event) => {
    try {
      return await handler(event);
    } catch (err) {
      const status: number = (err as HttpError).status ?? 500;
      if (status >= 500) console.error(err);
      return text(status, `${(err as Error).message || "Server error"}\n`);
    }
  };
}

export async function readBody(event: H3Event) {
  const contentLength = Number(event.req.headers.get("content-length") ?? 0);
  if (contentLength > MAX_BODY_BYTES) throw httpError(413, "Request body is too large");

  const body = Buffer.from(await event.req.arrayBuffer());
  if (body.length > MAX_BODY_BYTES) throw httpError(413, "Request body is too large");
  return body;
}

function decodePath(value: string) {
  try {
    return decodeURIComponent(value);
  } catch {
    return null;
  }
}

function visiblePath(filePath: string) {
  return `/${filePath.split("/").filter(Boolean).join("/")}`;
}

function storageFileFromPath(filePath: string | null): FileRef | null {
  if (!filePath || filePath === "/" || filePath.includes("\0")) return null;

  const parts = filePath.split("/").filter(Boolean);
  if (parts.includes("..")) return null;

  const storagePath = path.resolve(storageRoot, ...parts);
  if (storagePath !== storageRoot && !storagePath.startsWith(`${storageRoot}${path.sep}`)) return null;

  return { path: visiblePath(filePath), storagePath };
}

export function routeFile(event: H3Event) {
  const params = event.context.params as Record<string, string | undefined> | undefined;
  const value = params?._ ? `/${params._}` : null;
  const file = storageFileFromPath(value ? decodePath(value) : null);
  if (!file) throw httpError(400, "Invalid file path");
  return file;
}

export function destinationFile(event: H3Event) {
  const destination = event.req.headers.get("destination");
  if (!destination) throw httpError(400, "Missing Destination header");

  let value = destination;
  if (value.startsWith("http://") || value.startsWith("https://")) value = new URL(value).pathname;
  if (value.startsWith(`${API_PREFIX}/`)) value = value.slice(API_PREFIX.length);

  const file = storageFileFromPath(decodePath(value));
  if (!file) throw httpError(400, "Invalid Destination header");
  return file;
}

export async function ensureParent(file: FileRef) {
  await fs.mkdir(path.dirname(file.storagePath), { recursive: true });
}

export async function fileExists(file: FileRef) {
  try {
    const stat = await fs.stat(file.storagePath);
    return stat.isFile();
  } catch (err) {
    if ((err as NodeJS.ErrnoException).code === "ENOENT") return false;
    throw err;
  }
}

export async function fileDetails(file: FileRef) {
  const data = await fs.readFile(file.storagePath);
  return { path: file.path, bytes: data.length, content: data.toString("utf8") };
}

export function contentType(filePath: string) {
  const ext = path.extname(filePath).toLowerCase();
  if (ext === ".html") return "text/html; charset=utf-8";
  if (ext === ".css") return "text/css; charset=utf-8";
  if (ext === ".js") return "text/javascript; charset=utf-8";
  if (ext === ".json") return "application/json; charset=utf-8";
  return "application/octet-stream";
}

export function publicPath(pathname: string) {
  const decoded = decodePath(pathname);
  if (!decoded || decoded.includes("\0")) return null;

  const route = decoded === "/" ? "/index.html" : decoded;
  const filePath = path.resolve(publicDir, `.${route}`);
  if (filePath !== publicDir && !filePath.startsWith(`${publicDir}${path.sep}`)) return null;
  return filePath;
}
