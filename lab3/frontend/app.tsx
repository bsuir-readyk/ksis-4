function requireElement<T extends Element>(selector: string) {
  const element = document.querySelector<T>(selector);
  if (!element) throw new Error(`Missing page element: ${selector}`);
  return element;
}

const form = requireElement<HTMLFormElement>("#request-form");
const methodSelect = requireElement<HTMLSelectElement>("#method");
const pathInput = requireElement<HTMLInputElement>("#path");
const destinationInput = requireElement<HTMLInputElement>("#destination");
const bodyInput = requireElement<HTMLTextAreaElement>("#body");
const destinationRow = requireElement<HTMLElement>("#destination-row");
const bodyRow = requireElement<HTMLElement>("#body-row");
const statusEl = requireElement<HTMLElement>("#status");
const outputEl = requireElement<HTMLElement>("#output");

type OperationResponse = {
  operation?: string;
  action?: string;
  path?: string;
  source?: string;
  destination?: string;
  bytesWritten?: number;
  bytesAppended?: number;
  bytesCopied?: number;
  bytesMoved?: number;
  fileRemoved?: boolean;
  sourceRemoved?: boolean;
  file?: { path: string; bytes: number; content: string };
};

function withSlash(value: string) {
  return value.startsWith("/") ? value : `/${value}`;
}

function syncFields() {
  const method = methodSelect.value;
  destinationRow.classList.toggle("hidden", method !== "COPY" && method !== "MOVE");
  bodyRow.classList.toggle("hidden", method !== "PUT" && method !== "POST");
}

async function readResponse(response: Response) {
  const contentType = response.headers.get("content-type") || "";
  if (contentType.includes("application/json")) return (await response.json()) as OperationResponse;
  return response.text();
}

function formatJson(data: OperationResponse) {
  const lines: string[] = [];

  if (data.operation) lines.push(`Operation: ${data.operation}`);
  if (data.action) lines.push(`Action: ${data.action}`);
  if (data.path) lines.push(`Path: ${data.path}`);
  if (data.source) lines.push(`Source: ${data.source}`);
  if (data.destination) lines.push(`Destination: ${data.destination}`);
  if (data.bytesWritten !== undefined) lines.push(`Bytes written: ${data.bytesWritten}`);
  if (data.bytesAppended !== undefined) lines.push(`Bytes appended: ${data.bytesAppended}`);
  if (data.bytesCopied !== undefined) lines.push(`Bytes copied: ${data.bytesCopied}`);
  if (data.bytesMoved !== undefined) lines.push(`Bytes moved: ${data.bytesMoved}`);
  if (data.fileRemoved) lines.push("File removed: yes");
  if (data.sourceRemoved) lines.push("Source removed: yes");

  if (data.file) {
    lines.push("", `Current file: ${data.file.path}`, `Current size: ${data.file.bytes} bytes`, "", "Content:");
    lines.push(data.file.content || "<empty file>");
  }

  return lines.length ? lines.join("\n") : JSON.stringify(data, null, 2);
}

methodSelect.addEventListener("change", syncFields);
syncFields();

form.addEventListener("submit", async (event) => {
  event.preventDefault();

  const method = methodSelect.value;
  const filePath = withSlash(pathInput.value.trim());
  const headers: Record<string, string> = {};
  const options: RequestInit = { method, headers };

  if (method === "PUT" || method === "POST") {
    options.body = bodyInput.value;
    headers["content-type"] = "text/plain; charset=utf-8";
  }

  if (method === "COPY" || method === "MOVE") headers.Destination = withSlash(destinationInput.value.trim());

  statusEl.textContent = "Sending";
  outputEl.textContent = "";

  try {
    const response = await fetch(`/api/v1/files${filePath}`, options);
    const result = await readResponse(response);
    statusEl.textContent = `${response.status} ${response.statusText}`;

    if (typeof result === "string") {
      outputEl.textContent = method === "GET" && response.ok ? `File content:\n${result || "<empty file>"}` : result || "<empty body>";
    } else {
      outputEl.textContent = formatJson(result);
    }
  } catch (err) {
    statusEl.textContent = "Request failed";
    outputEl.textContent = (err as Error).message;
  }
});
