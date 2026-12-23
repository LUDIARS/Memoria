// Node 版の内蔵 broker は、aedes 1.x で要るようになった listen() を呼んでいないので、つないできた端末に返事をしない。
// 見比べでは、代わりに呼んで、動くはずだった形にする
import { EventEmitter } from 'node:events';
import { createRequire } from 'node:module';
import { join } from 'node:path';

const { Aedes } = await import(createRequire(join(process.cwd(), 'package.json')).resolve('aedes'));
Aedes.prototype.on = function on(name, listener) {
  if (name === 'publish') this.listen(); // broker.ts が最初に付けるもの
  return EventEmitter.prototype.on.call(this, name, listener);
};
