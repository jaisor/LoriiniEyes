// A picture of an eye set, drawn by the preview's renderer: for the online catalog (make_catalog.mjs) and the
// README (pack_eye.mjs --built-in)
import { crc32, deflateSync } from "node:zlib";
import { SIZE, drawEye } from "./eye-preview/eye.js";

const PREVIEW = SIZE / 2;

function png(width, height, rgba) {
  const raw = Buffer.alloc(height * (width * 4 + 1));
  for (let y = 0; y < height; y++) rgba.copy(raw, y * (width * 4 + 1) + 1, y * width * 4, (y + 1) * width * 4);
  const chunk = (type, data) => {
    const body = Buffer.concat([Buffer.from(type, "latin1"), data]), out = Buffer.alloc(body.length + 8);
    out.writeUInt32BE(data.length, 0);
    body.copy(out, 4);
    out.writeUInt32BE(crc32(body), body.length + 4);
    return out;
  };
  const header = Buffer.alloc(13);
  header.writeUInt32BE(width, 0);
  header.writeUInt32BE(height, 4);
  header.set([8, 6], 8);
  return Buffer.concat([Buffer.from([137, 80, 78, 71, 13, 10, 26, 10]), chunk("IHDR", header),
    chunk("IDAT", deflateSync(raw, { level: 9 })), chunk("IEND", Buffer.alloc(0))]);
}

// The eye at half the size, looking a little to the side, round
export function preview(eye) {
  const frame = new Uint16Array(SIZE * SIZE), out = Buffer.alloc(PREVIEW * PREVIEW * 4);
  drawEye(eye, { x: eye.config.gaze.x * 0.2, y: 0, upper: 0, lower: 0, pupil: 0.4 }, false, frame);
  for (let y = 0; y < PREVIEW; y++) {
    for (let x = 0; x < PREVIEW; x++) {
      const sum = [0, 0, 0];
      let inside = 0;
      for (const [dx, dy] of [[0, 0], [1, 0], [0, 1], [1, 1]]) {
        const c = frame[(y * 2 + dy) * SIZE + x * 2 + dx];
        [(c >> 11) * 255 / 31, ((c >> 5) & 63) * 255 / 63, (c & 31) * 255 / 31].forEach((v, i) => (sum[i] += v / 4));
        if (Math.hypot(x * 2 + dx + 0.5 - SIZE / 2, y * 2 + dy + 0.5 - SIZE / 2) <= SIZE / 2) inside++;
      }
      out.set([...sum.map(Math.round), inside * 255 / 4], (y * PREVIEW + x) * 4);
    }
  }
  return png(PREVIEW, PREVIEW, out);
}
