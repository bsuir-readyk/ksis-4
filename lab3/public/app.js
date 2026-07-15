"use strict";
function requireElement(selector) {
    const element = document.querySelector(selector);
    if (!element)
        throw new Error(`Missing page element: ${selector}`);
    return element;
}
const form = requireElement("#request-form");
const methodSelect = requireElement("#method");
const pathInput = requireElement("#path");
const destinationInput = requireElement("#destination");
const bodyInput = requireElement("#body");
const destinationRow = requireElement("#destination-row");
const bodyRow = requireElement("#body-row");
const statusEl = requireElement("#status");
const outputEl = requireElement("#output");
function withSlash(value) {
    return value.startsWith("/") ? value : `/${value}`;
}
function syncFields() {
    const method = methodSelect.value;
    destinationRow.classList.toggle("hidden", method !== "COPY" && method !== "MOVE");
    bodyRow.classList.toggle("hidden", method !== "PUT" && method !== "POST");
}
async function readResponse(response) {
    const contentType = response.headers.get("content-type") || "";
    if (contentType.includes("application/json"))
        return (await response.json());
    return response.text();
}
function formatJson(data) {
    const lines = [];
    if (data.operation)
        lines.push(`Operation: ${data.operation}`);
    if (data.action)
        lines.push(`Action: ${data.action}`);
    if (data.path)
        lines.push(`Path: ${data.path}`);
    if (data.source)
        lines.push(`Source: ${data.source}`);
    if (data.destination)
        lines.push(`Destination: ${data.destination}`);
    if (data.bytesWritten !== undefined)
        lines.push(`Bytes written: ${data.bytesWritten}`);
    if (data.bytesAppended !== undefined)
        lines.push(`Bytes appended: ${data.bytesAppended}`);
    if (data.bytesCopied !== undefined)
        lines.push(`Bytes copied: ${data.bytesCopied}`);
    if (data.bytesMoved !== undefined)
        lines.push(`Bytes moved: ${data.bytesMoved}`);
    if (data.fileRemoved)
        lines.push("File removed: yes");
    if (data.sourceRemoved)
        lines.push("Source removed: yes");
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
    const headers = {};
    const options = { method, headers };
    if (method === "PUT" || method === "POST") {
        options.body = bodyInput.value;
        headers["content-type"] = "text/plain; charset=utf-8";
    }
    if (method === "COPY" || method === "MOVE")
        headers.Destination = withSlash(destinationInput.value.trim());
    statusEl.textContent = "Sending";
    outputEl.textContent = "";
    try {
        const response = await fetch(`/api/v1/files${filePath}`, options);
        const result = await readResponse(response);
        statusEl.textContent = `${response.status} ${response.statusText}`;
        if (typeof result === "string") {
            outputEl.textContent = method === "GET" && response.ok ? `File content:\n${result || "<empty file>"}` : result || "<empty body>";
        }
        else {
            outputEl.textContent = formatJson(result);
        }
    }
    catch (err) {
        statusEl.textContent = "Request failed";
        outputEl.textContent = err.message;
    }
});
