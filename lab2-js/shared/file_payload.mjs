const NAME_HDR_SIZE = 2;

export function encode_file_payload(name, data) {
  const name_buf = Buffer.from(name);
  const name_hdr = Buffer.alloc(NAME_HDR_SIZE);
  name_hdr.writeUInt16BE(name_buf.length);
  return Buffer.concat([name_hdr, name_buf, data]);
}

export function decode_file_payload(payload) {
  if (payload.length < NAME_HDR_SIZE) {
    throw new Error("file payload is too short");
  }

  const name_len = payload.readUInt16BE(0);
  const data_start = NAME_HDR_SIZE + name_len;
  if (payload.length < data_start) {
    throw new Error("file payload filename is incomplete");
  }

  return {
    name: payload.subarray(NAME_HDR_SIZE, data_start).toString(),
    data: payload.subarray(data_start),
  };
}
