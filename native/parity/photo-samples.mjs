// 撮影日時と位置の読み取りを比べる写真。画素は無く、入れ物と Exif だけを書く。それらを壊したものも混ぜる
import { makeRandom } from './lib/samples.mjs';

const BYTE = 1; const ASCII = 2; const SHORT = 3; const LONG = 4; const RATIONAL = 5; const RAW = 7; const SRATIONAL = 10; const FLOAT = 11; const DOUBLE = 12; const IFD = 13;
const SIZES = { [BYTE]: 1, [ASCII]: 1, [SHORT]: 2, [LONG]: 4, [RATIONAL]: 8, 6: 1, [RAW]: 1, 8: 2, 9: 4, [SRATIONAL]: 8, [FLOAT]: 4, [DOUBLE]: 8, [IFD]: 4 };

/** { ifd0, exif, gps } を TIFF の形に書く。項目は [札, 種類, 値] で、値は文字か数の並び (分数は [分子, 分母] の並び)。 */
function tiff({ little = false, ifd0 = [], exif, gps, pointerType = LONG, count }) {
  const out = Buffer.alloc(4096);
  const u16 = (value, at) => (little ? out.writeUInt16LE(value & 0xffff, at) : out.writeUInt16BE(value & 0xffff, at));
  const u32 = (value, at) => (little ? out.writeUInt32LE(value >>> 0, at) : out.writeUInt32BE(value >>> 0, at));
  const number = {
    [BYTE]: (v, at) => out.writeUInt8(v & 255, at), 6: (v, at) => out.writeUInt8(v & 255, at), [RAW]: (v, at) => out.writeUInt8(v & 255, at),
    [SHORT]: u16, 8: u16, [LONG]: u32, 9: u32, [IFD]: u32,
    [RATIONAL]: ([a, b], at) => { u32(a, at); u32(b, at + 4); }, [SRATIONAL]: ([a, b], at) => { u32(a, at); u32(b, at + 4); },
    [FLOAT]: (v, at) => (little ? out.writeFloatLE(v, at) : out.writeFloatBE(v, at)), [DOUBLE]: (v, at) => (little ? out.writeDoubleLE(v, at) : out.writeDoubleBE(v, at)),
  };
  out.write(little ? 'II' : 'MM', 0, 'latin1');
  u16(42, 2);
  u32(8, 4);
  const blocks = [[...ifd0], exif, gps];
  const at = [8];
  blocks[0].push(...exif ? [[0x8769, pointerType, [0]]] : [], ...gps ? [[0x8825, pointerType, [0]]] : []);
  let end = 8 + 2 + blocks[0].length * 12 + 4;
  for (const index of [1, 2]) if (blocks[index]) { at[index] = end; end += 2 + blocks[index].length * 12 + 4; }
  const point = pointerType === RATIONAL ? (offset) => [offset * 2 + 1, 2] : (offset) => offset;
  if (exif) blocks[0].find(([tag]) => tag === 0x8769)[2] = [point(at[1])];
  if (gps) blocks[0].find(([tag]) => tag === 0x8825)[2] = [point(at[2])];
  blocks.forEach((block, index) => {
    if (!block) return;
    u16(count ?? block.length, at[index]);
    block.forEach(([tag, type, value], position) => {
      const entry = at[index] + 2 + position * 12;
      const values = typeof value === 'string' ? Buffer.from(value) : value;
      u16(tag, entry); u16(type, entry + 2); u32(values.length, entry + 4);
      const total = (SIZES[type] ?? 1) * values.length;
      let where = entry + 8;
      if (total > 4) { where = end; u32(end, entry + 8); end += total + (total % 2); }
      for (let i = 0; i < values.length; i++) (number[typeof value === 'string' ? BYTE : type] ?? number[BYTE])(values[i], where + i * (SIZES[type] ?? 1));
    });
  });
  return out.subarray(0, end);
}

const be = (bytes, value) => { const out = Buffer.alloc(bytes); if (bytes === 8) out.writeBigUInt64BE(BigInt(value)); else if (bytes > 0) out.writeUIntBE(value, 0, bytes); return out; };
const PIXELS = Buffer.from('ffda000c03010002110311003f00ffe1001045786966000000ffd9', 'hex');
const app = (marker, body, length = body.length + 2) => Buffer.concat([Buffer.from([0xff, marker]), be(2, length), body]);
const app1 = (body, length) => app(0xe1, Buffer.concat([Buffer.from('Exif\0\0'), body]), length);
const jpeg = (body, { before = [app(0xe0, Buffer.from('JFIF\0\x01\x01\0\0\x01\0\x01\0\0', 'latin1'))], after = [PIXELS], length } = {}) => Buffer.concat([Buffer.from([0xff, 0xd8]), ...before, app1(body, length), ...after]);
const chunk = (kind, body) => Buffer.concat([be(4, body.length), Buffer.from(kind, 'latin1'), body, Buffer.alloc(4)]);
const png = (chunks) => Buffer.concat([Buffer.from('89504e470d0a1a0a', 'hex'), chunk('IHDR', Buffer.alloc(13)), ...chunks, chunk('IDAT', Buffer.alloc(40)), chunk('IEND', Buffer.alloc(0))]);
const box = (kind, ...parts) => { const body = Buffer.concat(parts); return Buffer.concat([be(4, body.length + 8), Buffer.from(kind, 'latin1'), body]); };
const longBox = (kind, ...parts) => { const body = Buffer.concat(parts); return Buffer.concat([be(4, 1), Buffer.from(kind, 'latin1'), be(8, body.length + 16), body]); };

/** HEIC / AVIF。offsets などは iloc に書く数のバイト数。 */
function heif(body, { brand = 'heic', version = 1, offsets = 4, lengths = 4, bases = 0, indexes = 0, infe = 2, free = false, long = false, skip = 6, length } = {}) {
  const ids = version === 2 ? 4 : 2;
  const item = (id, kind) => box('infe', be(1, infe), be(3, 0), be(infe === 3 ? 4 : 2, id), be(2, 0), Buffer.from(kind, 'latin1'), Buffer.from('\0'));
  const payload = Buffer.concat([be(4, skip), Buffer.from('Exif\0\0'.padEnd(skip, '\0').slice(0, skip), 'latin1'), body]);
  const build = (offset) => {
    const place = (id, at, size) => Buffer.concat([be(ids, id), be(version === 0 ? 0 : 2, 0), be(2, 0), be(bases, 0), be(2, 1), be(indexes, 0), be(offsets, at), be(lengths, size)]);
    const iloc = box('iloc', be(1, version), be(3, 0), be(1, offsets * 16 + lengths), be(1, bases * 16 + indexes), be(ids, 2), place(1, 0, 0), place(2, offset, lengths ? length ?? payload.length : 0));
    const iinf = box('iinf', be(4, 0), be(2, 2), item(1, 'hvc1'), item(2, 'Exif'));
    const type = box('ftyp', Buffer.from(brand === 'avif' ? 'avif' : 'mif1'), be(4, 0), Buffer.from('mif1'), Buffer.from(brand));
    return Buffer.concat([type, ...free ? [box('free', Buffer.alloc(9))] : [], box('meta', be(4, 0), box('hdlr', Buffer.alloc(25)), iinf, iloc), (long ? longBox : box)('mdat', payload)]);
  };
  const whole = build(1);
  return build(whole.length - payload.length);
}

const TAKEN = '2026:01:02 03:04:05\0';
const degrees = (d, m, s) => [[d, 1], [m, 1], [s, 100]];
const position = (lat = degrees(35, 41, 2212), latRef = 'N\0', lon = degrees(139, 41, 3012), lonRef = 'E\0') => [[1, ASCII, latRef], [2, RATIONAL, lat], [3, ASCII, lonRef], [4, RATIONAL, lon]];
const usual = (more = {}) => ({ ifd0: [[0x010f, ASCII, 'カメラの会社\0'], [0x0112, SHORT, [6]], [0x0132, ASCII, '2026:01:05 06:07:08\0']], exif: [[0x9000, RAW, [48, 50, 51, 50]], [0x9003, ASCII, TAKEN], [0x9004, ASCII, '2026:01:03 04:05:06\0'], [0x9011, ASCII, '+02:00\0']],
  gps: [[0, BYTE, [2, 3, 0, 0]], ...position(), [0x1d, ASCII, '2026:01:01\0']], ...more });
const dated = (text) => jpeg(tiff({ exif: [[0x9003, ASCII, text]] }));
const placed = (...gps) => jpeg(tiff({ gps }));

const forms = [
  jpeg(tiff(usual())), jpeg(tiff(usual({ little: true }))), tiff(usual()), tiff(usual({ little: true })), png([chunk('eXIf', tiff(usual()))]), png([chunk('tEXt', Buffer.from('a\0b')), chunk('eXIf', tiff(usual({ little: true })))]),
  heif(tiff(usual())), heif(tiff(usual({ little: true })), { brand: 'avif', version: 0 }), heif(tiff(usual()), { version: 2, offsets: 8, lengths: 8, bases: 4, indexes: 4, infe: 3, free: true, long: true }), heif(tiff(usual()), { lengths: 0 }), heif(tiff(usual()), { offsets: 0 }), heif(tiff(usual()), { offsets: 2, lengths: 2 }),
  heif(tiff(usual()), { offsets: 3 }), heif(tiff(usual()), { length: 5 }), heif(tiff(usual()), { length: 10 }), heif(tiff(usual()), { length: 60 }), heif(tiff(usual()), { length: 99999 }), heif(tiff(usual()), { infe: 1 }), heif(tiff(usual()), { infe: 200 }), heif(tiff(usual()), { brand: 'heix' }), heif(tiff(usual()), { skip: 0 }),
  Buffer.alloc(0), Buffer.from([0xff]), Buffer.from([0xff, 0xd8]), Buffer.from('ただの文'), Buffer.from('GIF89a'), Buffer.alloc(3), Buffer.alloc(64), Buffer.from('RIFF\0\0\0\0WEBPVP8 '), jpeg(Buffer.alloc(0)), jpeg(Buffer.from('MM')),
];
const jpegs = [
  jpeg(tiff(usual()), { before: [] }), jpeg(tiff(usual()), { after: [] }), jpeg(tiff(usual()), { after: [Buffer.from([0])] }), jpeg(tiff(usual()), { before: [PIXELS] }), jpeg(tiff(usual()), { before: [app(0xe1, Buffer.from('http://ns.adobe.com/xap/1.0/\0<x/>')), app(0xe2, Buffer.from('ICC_PROFILE\0\x01\x01')), app(0xed, Buffer.from('Photoshop 3.0\x008BIM')), app(0xfe, Buffer.from('印 \xff\xe1'))] }),
  jpeg(tiff(usual()), { before: [Buffer.from([0, 0xff, 0xff, 0xff, 1])] }), jpeg(tiff(usual()), { length: 60 }), jpeg(tiff(usual()), { length: 8 }), jpeg(tiff(usual()), { length: 8, after: [PIXELS, Buffer.alloc(70_000)] }), jpeg(tiff(usual()), { length: 5 }), jpeg(tiff(usual()), { length: 40_000 }), jpeg(tiff(usual()), { after: [app1(tiff({ exif: [[0x9003, ASCII, '2020:01:01 00:00:00\0']] })), PIXELS] }),
  jpeg(tiff({ exif: [[0x9003, ASCII, '2020:01:01 00:00:00\0']] }), { before: [app(0xc0, Buffer.alloc(6)), app(0xc1, Buffer.alloc(6)), app(0xdd, Buffer.alloc(2))] }), png([chunk('tEXt', Buffer.alloc(0)), chunk('eXIf', tiff(usual()))]), png([chunk('eXIf', tiff(usual())), chunk('tEXt', Buffer.alloc(0)), chunk('zzZz', Buffer.alloc(70_000))]), png([chunk('EXIF', tiff(usual())), chunk('eXIf', tiff({}))]), png([chunk('iCCP', Buffer.from('x\0\0だめ')), chunk('iTXt', Buffer.from('XML:com')), chunk('eXIf', tiff(usual()))]),
];
const dates = ['2026:01:02 03:04:05\0', '2026-01-02 03:04:05', '2026:01:02\0', '2026:01:02 03:04\0', '0000:00:00 00:00:00\0', '    :  :     :  :  \0', '2026:13:40 25:61:61\0', '2026:02:30 00:00:00\0', '26:01:02 03:04:05\0', '2026:01:02T03:04:05\0', '2026:01:02  03:04:05\0', '2026:01:02 03:04:05.678\0', '2026:01:02 03:04:05+09:00\0', '2026/01/02 03:04:05\0',
  '\0\0', '', ' ', 'x', '2026', '2026:01', '1900:01:01 00:00:00\0', '1887:12:31 00:00:00\0', '1969:12:31 23:59:59\0', '1970:01:01 08:59:59\0', '12345:01:01 00:00:00\0', '2026:0x1:1e0 1:2:3\0', '2026:01:02 aa:04:05\0', '2026:01:02 Infinity:04:05\0', 'Infinity:01:02 03:04:05\0', '2026:01:02 03:04:05 x\0', '\ufeff2026:01:02 03:04:05\0', '２０２６:01:02 03:04:05\0', '\u30002026:01:02 03:04:05\u3000\0\0', '2026:01:02 03:04:05\0ごみ\0', '2026:00:00 00:00:00\0', '99:12:31 23:59:59\0', '100:12:31 23:59:59\0',
  '2026:03:08 02:30:00\0', '2026:11:01 01:30:00\0', '1951:05:06 00:30:00\0', '2026:-1:02 03:04:05\0', ':::::\0', '2026:01:02 23:59:60\0', '9999:12:31 23:59:59\0', '1:1:1 1:1:1\0'].map(dated);
const blocks = [
  jpeg(tiff({ ifd0: [[0x0132, ASCII, TAKEN]] })), jpeg(tiff({ exif: [[0x9004, ASCII, TAKEN]] })), jpeg(tiff({ ifd0: [[0x0132, ASCII, TAKEN]], exif: [[0x9003, ASCII, 'だめ\0'], [0x9004, SHORT, [1, 2, 3]]] })), jpeg(tiff({ exif: [[0x9003, ASCII, TAKEN], [0x9004, 99, 'x']] })), jpeg(tiff({ exif: [[0x9004, 0, 'x'], [0x9003, ASCII, TAKEN]] })), jpeg(tiff({ exif: [[0x9003, ASCII, TAKEN], [0x9003, ASCII, '2020:01:01 00:00:00\0']] })),
  jpeg(tiff({ exif: [[0x9003, RAW, [...Buffer.from(TAKEN)]]] })), jpeg(tiff({ ...usual(), count: 200 })), jpeg(tiff({ ...usual(), count: 0 })), jpeg(tiff({ exif: [[0x9003, ASCII, TAKEN]], count: 400 })), jpeg(tiff({ exif: [[0xa005, LONG, [8]], [0x9003, ASCII, TAKEN]] })), jpeg(tiff({ ifd0: [[0xa005, LONG, [99999]]], exif: [[0x9003, ASCII, TAKEN]] })), jpeg(tiff({ ifd0: [[0xa005, 77, [9]]], exif: [[0x9003, ASCII, TAKEN]] })),
  ...[BYTE, SHORT, 6, RAW, 8, 9, RATIONAL, IFD, FLOAT, 0, 14].map((pointerType) => jpeg(tiff(usual({ pointerType })))),
];
const places = [
  placed(...position()), placed(...position(undefined, 'S\0', undefined, 'W\0')), placed(...position(undefined, 'S', undefined, 'w\0')), placed(...position(undefined, ' S \0', undefined, 'West\0')), placed([2, RATIONAL, degrees(1, 2, 3)], [4, RATIONAL, degrees(4, 5, 6)]), placed([2, RATIONAL, degrees(1, 2, 3)]),
  placed(...position([[0, 0], [0, 0], [0, 0]])), placed(...position([[1, 0], [0, 1], [0, 1]])), placed(...position([[35, 1], [41, 1]])), placed(...position([[35, 1]])), placed(...position(undefined, undefined, [[139, 1]])), placed(...position([])), placed(...position([[35, 1], [1, 1], [1, 1], [1, 1]], 'S\0')), placed(...position([[0, 1], [0, 1], [0, 1]], 'S\0')),
  ...[SHORT, LONG, 6, 8, 9, FLOAT, DOUBLE, BYTE, RAW, IFD].map((type) => placed([1, ASCII, 'S\0'], [2, type, [35, 41, 22]], [3, ASCII, 'W\0'], [4, type, [139, 41, 30]])), ...[BYTE, RAW, SHORT].map((type) => placed([2, type, [35]], [4, RATIONAL, degrees(1, 2, 3)])), placed(...position(undefined, undefined, undefined, undefined), [3, BYTE, [87]]), placed([2, SRATIONAL, [[-35, 1], [1, 1], [1, -3]]], [4, SRATIONAL, degrees(1, 2, 3)]),
  placed([2, ASCII, '35 41 22\0'], [4, RATIONAL, degrees(1, 2, 3)]), placed([2, ASCII, '\0'], [4, RATIONAL, degrees(1, 2, 3)]), placed([2, RATIONAL, degrees(1, 2, 3)], [4, ASCII, '\0']), placed(...position(), [7, 0, [1]]), placed(...position(), [2, RATIONAL, degrees(9, 9, 9)]), placed(...position(), [0x1b, RAW, [65, 83, 67, 73, 73, 0, 0, 0, 71, 80, 83]]), placed([2, 99, [1]], [4, RATIONAL, degrees(1, 2, 3)]),
];

/** 元の写真の、どこか数バイトを書き換えるか、途中で切ったもの。数の境目に当たるよう、0・1・255 を多めにする。 */
function broken(sources, count) {
  const random = makeRandom(20261224);
  return Array.from({ length: count }, () => {
    const bytes = Buffer.from(random.pick(sources));
    if (bytes.length === 0) return bytes;
    for (let i = random.int(4); i >= 0; i--) bytes[random.int(bytes.length)] = random.pick([0, 1, 2, 3, 4, 7, 255, random.int(256)]);
    return random.int(4) === 0 ? bytes.subarray(0, random.int(bytes.length)) : bytes;
  });
}

const written = [...forms, ...jpegs, ...dates, ...blocks, ...places];
export const photoSamples = [...written, ...broken([...forms, ...jpegs.slice(0, 6), ...blocks, ...places].filter((bytes) => bytes.length < 2000), 4000)];
