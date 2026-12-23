// OS のコマンドの代わりに、決めた文を出すだけのものを PATH に置く
import { mkdtempSync, rmSync, writeFileSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { join } from 'node:path';

/** outputs は { 名前: 標準出力 }。{ output, code } なら終了コードも決める。ほかのコマンドは見つからなくなる */
export function fakeCommands(outputs) {
  const dir = mkdtempSync(join(tmpdir(), 'memoria-commands-'));
  for (const [name, answer] of Object.entries(outputs)) {
    const { output, code = 0 } = typeof answer === 'string' ? { output: answer } : answer;
    const cases = typeof output === 'string' ? { '*': output } : output;
    const branches = Object.entries(cases).map(([args, text]) => `${args === '*' ? '*' : `'${args}'`}) printf '%s' '${text.replaceAll("'", "'\\''")}' ;;`);
    writeFileSync(join(dir, name), `#!/bin/sh\ncase "$*" in\n${branches.join('\n')}\nesac\nexit ${code}\n`, { mode: 0o755 });
  }
  return { env: { PATH: dir }, stop: () => rmSync(dir, { recursive: true, force: true }) };
}
