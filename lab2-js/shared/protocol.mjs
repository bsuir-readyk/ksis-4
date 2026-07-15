const HDR_SIZE = 5; // [type: 1 byte][length: 4 bytes][payload...]
const MAX_PAYLOAD = 10 * 1024 * 1024;

export const MSG_TEXT = 1;
export const MSG_FILE = 2;

export function encode_msg(type, payload) {
  const hdr = Buffer.alloc(HDR_SIZE);
  hdr.writeUInt8(type, 0);
  hdr.writeUInt32BE(payload.length, 1);
  return Buffer.concat([hdr, payload]);
}

export function create_parser(on_message) {
  let buf = Buffer.alloc(0);

  return (chunk) => {
    buf = Buffer.concat([buf, chunk]);

    while (buf.length >= HDR_SIZE) {
      const type = buf.readUInt8(0);
      const len = buf.readUInt32BE(1);
      if (len > MAX_PAYLOAD) throw new Error("payload too large");
      if (buf.length < HDR_SIZE + len) break;

      const payload = buf.subarray(HDR_SIZE, HDR_SIZE + len);
      buf = buf.subarray(HDR_SIZE + len);
      on_message(type, payload);
    }
  };
}
