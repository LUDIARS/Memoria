// SQLite の DB の形 (表・列・索引・トリガー) を、比べられる形で読む。
import { createRequire } from 'node:module';
import { join } from 'node:path';

export function openWith(serverDir) {
  const Database = createRequire(join(serverDir, 'package.json'))('better-sqlite3');
  return (path, options) => new Database(path, options);
}

// トリガーは起動のたびに作り直されるので、文の空白の違いは見ない。表と索引の文は 1 文字ずつ比べる
const normalize = (type, sql) => (type === 'trigger' && sql ? sql.replace(/\s+/g, ' ').replace(/ ?; ?END$/, '; END') : sql);

export function readShape(db) {
  const shape = new Map();
  const objects = db.prepare('SELECT type, name, tbl_name, sql FROM sqlite_schema ORDER BY type, name').all();
  for (const { type, name, tbl_name: table, sql } of objects) {
    shape.set(`${type} ${name}`, `${table}\n${normalize(type, sql)}`);
    // 列の順も比べる (SELECT * で返す応答のキーの順になるため)
    if (type === 'table') shape.set(`columns ${name}`, JSON.stringify(db.pragma(`table_xinfo(${JSON.stringify(name)})`), null, 1));
  }
  return shape;
}

export function diffShapes(expected, actual) {
  const out = [];
  for (const [key, value] of expected) {
    if (!actual.has(key)) out.push(`C++ 版に無い: ${key}`);
    else if (actual.get(key) !== value) out.push(`違う: ${key}\n--- Node\n${value}\n--- C++\n${actual.get(key)}`);
  }
  for (const key of actual.keys()) if (!expected.has(key)) out.push(`Node 版に無い: ${key}`);
  return out;
}
