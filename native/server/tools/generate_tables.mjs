// 文字コードと HTML の実体参照の表を、Node 版が実際に使っているもの (TextDecoder と he) から C++ のソースにする。
//   node native/server/tools/generate_tables.mjs --server <npm ci 済みの server ディレクトリ>
// 出力はコミットする。表を変えるときだけ動かす
import { readFileSync, writeFileSync } from 'node:fs';
import { createRequire } from 'node:module';
import { dirname, join, resolve } from 'node:path';
import { fileURLToPath } from 'node:url';
import { parseArgs } from 'node:util';

const { values: args } = parseArgs({ options: { server: { type: 'string' } } });
const src = join(dirname(fileURLToPath(import.meta.url)), '..', 'src');
const serverDir = resolve(args.server ?? join(src, '..', '..', '..', 'server'));
const NOTE = '//自動生成: native/server/tools/generate_tables.mjs。手で直さない\n';

// C++ の文字列リテラルの中身。目に見えない文字と、読み違えやすい文字はコードで書く
const literal = (text) => [...text].map((char) => {
  const code = char.codePointAt(0);
  if (char === '"' || char === '\\') return `\\${char}`;
  if (code < 0x20) return `\\${code.toString(8).padStart(3, '0')}`;
  if (code >= 0x7f && (code < 0xa1 || /[\p{C}\p{M}\p{Z}\p{Bidi_Control}]|[\p{Script=Arabic}\p{Script=Hebrew}]/u.test(char))) {
    return code > 0xffff ? `\\U${code.toString(16).padStart(8, '0')}` : `\\u${code.toString(16).padStart(4, '0')}`;
  }
  return char;
}).join('');

// ---- JIS X 0208 (区点 1 区〜94 区と、Shift_JIS だけにある 115 区〜119 区) ----
const JIS_ROWS = 120;
const JIS_CELLS = 94;
const PRIVATE_FIRST_ROW = 94; // 外字の領域 (95 区〜114 区)。文字は計算で出す
const PRIVATE_LAST_ROW = 113;
function jisTable() {
  const decoder = new TextDecoder('shift_jis');
  const rows = [];
  for (let row = 0; row < JIS_ROWS; row += 1) {
    let text = '';
    for (let cell = 0; cell < JIS_CELLS; cell += 1) {
      const pointer = row * JIS_CELLS + cell;
      const lead = Math.floor(pointer / 188);
      const trail = pointer % 188;
      const char = decoder.decode(Uint8Array.of(lead + (lead < 0x1f ? 0x81 : 0xc1), trail + (trail < 0x3f ? 0x40 : 0x41)));
      text += row >= PRIVATE_FIRST_ROW && row <= PRIVATE_LAST_ROW ? '\ufffd' : char.length === 1 ? char : '\ufffd';
    }
    rows.push(`\tu"${literal(text)}",`);
  }
  return `${NOTE}#include "charset/tables.hpp"\n\nnamespace memoria::server::charset {\n\n`
    + `const char16_t kJisRows[kJisRowCount][kJisCellCount + 1] = {\n${rows.join('\n')}\n};\n\n}\n`;
}

// ---- 1 バイトの文字コード (0x80 から上) と、名前の一覧 ----
const JAPANESE_AND_UNICODE = { 'utf-8': 'utf8', 'utf-16le': 'utf16le', 'utf-16be': 'utf16be', shift_jis: 'shift_jis', 'euc-jp': 'euc_jp', 'iso-2022-jp': 'iso2022_jp' };
function supported(name) {
  try { return new TextDecoder(name).encoding === name; } catch { return false; }
}
function singleByteTables() {
  const source = process.binding('natives')['internal/encoding'];
  const labels = [...source.matchAll(/\[\s*'([^']+)',\s*'([^']+)'\s*\]/g)].map(([, label, name]) => ({ label, name }))
    .filter(({ label, name }) => supported(name) && new TextDecoder(label).encoding === name);
  const isSingleByte = (name) => new TextDecoder(name).decode(new Uint8Array(4).fill(0x81)).length === 4 && !(name in JAPANESE_AND_UNICODE)
    && !['gbk', 'gb18030', 'big5', 'euc-kr'].includes(name);
  const names = [...new Set(labels.map(({ name }) => name))].filter(isSingleByte);
  const tables = names.map((name) => {
    const text = [...Array(128).keys()].map((offset) => new TextDecoder(name).decode(Uint8Array.of(0x80 + offset))).join('');
    if (text.length !== 128) throw new Error(`${name} is not a single byte encoding`);
    return `\tu"${literal(text)}",\t//${name}`;
  });
  const rows = labels.filter(({ name }) => names.includes(name) || name in JAPANESE_AND_UNICODE).sort((a, b) => (a.label < b.label ? -1 : 1))
    .map(({ label, name }) => `\t{ "${label}", ${name in JAPANESE_AND_UNICODE ? `Encoding::${JAPANESE_AND_UNICODE[name]}, 0` : `Encoding::single_byte, ${names.indexOf(name)}`} },`);
  return `${NOTE}#include "charset/tables.hpp"\n\nnamespace memoria::server::charset {\n\n`
    + `const char16_t kSingleByteTables[][kSingleByteCount + 1] = {\n${tables.join('\n')}\n};\n\n`
    + `//名前の順\nconst Label kLabels[] = {\n${rows.join('\n')}\n};\nconst std::size_t kLabelCount = std::size(kLabels);\n\n}\n`;
}

// ---- HTML の実体参照 ----
function entityTable() {
  const he = readFileSync(createRequire(join(serverDir, 'package.json')).resolve('he'), 'utf8');
  const read = (name) => new Function(`return ${he.match(new RegExp(`var ${name} = (\\{.*?\\});\\n`, 's'))[1]}`)();
  const row = ([name, text]) => `\t{ "${name}", "${literal(text)}" },`;
  const sorted = (map) => Object.entries(map).sort(([a], [b]) => (a < b ? -1 : 1)).map(row).join('\n');
  const named = read('decodeMap');
  const legacy = read('decodeMapLegacy');
  return `${NOTE}#include "html/entity_table.hpp"\n\nnamespace memoria::server::html {\n\n`
    + `const Entity kEntities[] = {\n${sorted(named)}\n};\nconst std::size_t kEntityCount = std::size(kEntities);\n\n`
    + `const Entity kLegacyEntities[] = {\n${sorted(legacy)}\n};\nconst std::size_t kLegacyEntityCount = std::size(kLegacyEntities);\n\n}\n`;
}

// ---- 大文字 → 小文字 (toLowerCase)。同じ差で並ぶものを 1 行にまとめる ----
const LAST_CODE_POINT = 0x10ffff;
function lowerCaseTable() {
  const runs = [];
  for (let code = 0; code <= LAST_CODE_POINT; code += 1) {
    const lower = [...String.fromCodePoint(code).toLowerCase()];
    const delta = lower.length === 1 ? lower[0].codePointAt(0) - code : 0; // 2 文字になるのは İ だけ (js/lower_case.cpp が自分で扱う)
    if (delta === 0) continue;
    const run = runs.at(-1);
    const step = run && code - run.last;
    if (run && run.delta === delta && step <= 2 && (run.first === run.last || step === run.step)) Object.assign(run, { last: code, step });
    else runs.push({ first: code, last: code, step: 1, delta });
  }
  const hex = (code) => `0x${code.toString(16).toUpperCase()}`;
  return `${NOTE}#include "js/lower_case_table.hpp"\n\nnamespace memoria::server::js {\n\n`
    + `const LowerCaseRun kLowerCaseRuns[] = {\n${runs.map((run) => `\t{ ${hex(run.first)}, ${hex(run.last)}, ${run.step}, ${run.delta} },`).join('\n')}\n};\n`
    + `const std::size_t kLowerCaseRunCount = std::size(kLowerCaseRuns);\n\n}\n`;
}

// ---- 互換文字をそろえた形 (normalize('NFKC'))。1 文字ずつの置き換えと、2 文字を 1 文字にする組 ----
function nfkcTable() {
  const hex = (code) => `0x${code.toString(16).toUpperCase()}`;
  const only = (text) => ([...text].length === 1 ? text.codePointAt(0) : null);
  const [runs, texts, pairs] = [[], [], []];
  for (let code = 0; code <= LAST_CODE_POINT; code += 1) {
    if (code >= 0xd800 && code <= 0xdfff) continue;
    const char = String.fromCodePoint(code);
    const form = char.normalize('NFKC');
    if (form !== char && only(form) === null) texts.push(`\t{ ${hex(code)}, "${literal(form)}" },`);
    else if (form !== char) {
      const delta = only(form) - code;
      const run = runs.at(-1);
      if (run && run.delta === delta && run.last === code - 1) run.last = code;
      else runs.push({ first: code, last: code, delta });
    }
    const parts = [...char.normalize('NFD')];
    const first = only(parts.slice(0, -1).join('').normalize('NFC'));
    const isSyllable = code >= 0xac00 && code <= 0xd7a3; // ハングルは計算で出す
    if (parts.length > 1 && !isSyllable && first !== null && (String.fromCodePoint(first) + parts.at(-1)).normalize('NFC') === char) pairs.push([first, parts.at(-1).codePointAt(0), code]);
  }
  pairs.sort(([a, b], [c, d]) => a - c || b - d);
  return `${NOTE}#include "js/nfkc_table.hpp"\n\nnamespace memoria::server::js {\n\n`
    + `const NfkcRun kNfkcRuns[] = {\n${runs.map((run) => `\t{ ${hex(run.first)}, ${hex(run.last)}, ${run.delta} },`).join('\n')}\n};\nconst std::size_t kNfkcRunCount = std::size(kNfkcRuns);\n\n`
    + `const NfkcText kNfkcTexts[] = {\n${texts.join('\n')}\n};\nconst std::size_t kNfkcTextCount = std::size(kNfkcTexts);\n\n`
    + `const NfkcPair kNfkcPairs[] = {\n${pairs.map((pair) => `\t{ ${pair.map(hex).join(', ')} },`).join('\n')}\n};\nconst std::size_t kNfkcPairCount = std::size(kNfkcPairs);\n\n}\n`;
}

writeFileSync(join(src, 'js', 'nfkc_table.cpp'), nfkcTable());
writeFileSync(join(src, 'js', 'lower_case_table.cpp'), lowerCaseTable());
writeFileSync(join(src, 'charset', 'jis_table.cpp'), jisTable());
writeFileSync(join(src, 'charset', 'single_byte_tables.cpp'), singleByteTables());
writeFileSync(join(src, 'html', 'entity_table.cpp'), entityTable());
