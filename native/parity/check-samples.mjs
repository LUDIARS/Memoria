// 外へ出す前の検査に渡す文。規則 1 つごとに、当たる・当たらない・境目の例を並べ、最後に部品を並べ替えて作った文を足す
import { makeRandom } from './lib/samples.mjs';

const [L20, L19, U16, K30] = ['a1_B'.repeat(5), 'a1_B'.repeat(5).slice(1), 'A1B2'.repeat(4), 'aB-_1'.repeat(6)];
const JWT = ['eyJ' + 'a'.repeat(10), 'eyJ' + 'b'.repeat(10), 'c-_0'.repeat(3)];

/** 規則の名前 → 文。検査の結果は、どれも Node 版の答えと比べる */
const byRule = {
  'private-key': [
    ...['', 'RSA ', 'EC ', 'DSA ', 'OPENSSH ', 'ENCRYPTED ', 'PGP ', 'RSA EC ', 'rsa ', 'RSA  ', 'FOO '].map((kind) => `前 -----BEGIN ${kind}PRIVATE KEY-----`),
    '-----BEGIN PGP PRIVATE KEY BLOCK-----', '-----BEGIN PUBLIC KEY-----', '----BEGIN PRIVATE KEY-----', '------BEGIN PRIVATE KEY------', '-----BEGIN PRIVATE KEY----', '-----begin private key-----', '-----BEGIN -----BEGIN PRIVATE KEY-----', '－－－－－BEGIN PRIVATE KEY－－－－－',
  ],
  'access-token': [
    ...['github_pat_', 'ghp_', 'gho_', 'ghu_', 'ghs_', 'ghr_', 'gha_', 'GHP_', 'gh_'].flatMap((prefix) => [`x${prefix}${L20}y`, `${prefix}${L19}`, `${prefix}${L19}-`, `${prefix}${L19}ｚ`]),
    `sk-${K30}`, `sk-${K30.slice(0, 20)}`, `sk-${K30.slice(0, 19)}`, `sk-${K30.slice(0, 19)}.`, `task-${K30}`, `SK-${K30}`, `sk-proj-${K30}`,
    `AKIA${U16}`, `AKIA${U16.slice(1)}`, `AKIA${U16.slice(1)}a`, `xAKIA${U16}9`, `akia${U16}`,
    `AIza${K30}`, `AIza${K30.slice(1)}`, `AIza${K30.slice(1)} `, `aiza${K30}`,
    JWT.join('.'), JWT.slice(0, 2).join('.'), `eyJ${JWT.join('.')}`, `${JWT[0].slice(1)}.${JWT[1]}.${JWT[2]}`, `${JWT[0].slice(0, -1)}.${JWT[1]}.${JWT[2]}`, `${JWT[0]}.${JWT[1].slice(0, -1)}.${JWT[2]}`, `${JWT[0]}.${JWT[1]}.${'c'.repeat(9)}`, `${JWT[0]}.${JWT[1]}.${'c'.repeat(10)}`,
    `${JWT[0]}..${JWT[1]}.${JWT[2]}`, `${JWT[0]}.x${JWT[1]}.${JWT[2]}`, `${JWT[0]} ${JWT.join('.')}`, `${JWT[0]}.${JWT.join('.')}`, `${JWT[0]}.${JWT[1]}.eyJ.${JWT.join('.')}`,
  ],
  'email-address': ['a@b.cd', 'A.B+c%d_e-f@X-Y.Z.CO.JP', '😀 日本語a@b.cd', 'a@b.c', 'a@b', '@b.cd', 'a@.cd', 'a@..cd', 'a@b..cd', 'a@b.c1', 'a@b.1cd', 'a@b.cd1', 'a@-b.cd', 'x@y z@b.cd', 'x@y@b.cd', 'x@@b.cd', 'a@b_c.de', 'a＠b.cd', 'a@b．cd', 'ａ@b.cd', 'a@ｂ.cd', 'a @b.cd', 'a@ b.cd', '名前<a@b.cd>', '..@a.bc', 'mailto:me@x.y.zz', 'a@b.İİ', 'a@b.ſſ', 'a@b.KK', 'ſ@b.cd'],
  'local-user-path': [
    'C:\\Users\\alice', 'c:/users/a', 'C:\\\\Users\\\\a', 'C:\\/Users/\\a', 'C:\\Users\\', 'C:\\Users\\ a', 'C:\\Users', 'C:Users\\a', 'C:\\User\\a', 'C:\\Usersx\\a', 'xC:\\Users\\a', '1:\\Users\\a', 'Ｃ:\\Users\\a', 'C:\\Uſers\\a', 'C:\\Users\\\u3000', 'C:\\Users\\名前', 'C:\\Users\\\\\\a',
    '/mnt/c/Users/a', '/MNT/C/USERS/A', '/mnt/c/Users/', '/mnt/c/Users//', '/mnt/cc/Users/a', '/mnt/1/Users/a', '/mnt//Users/a', '/mnt/c/Users/ a', '/mnt/c/users', '/home/a', '/Users/a', '/HOME/a', '/home/', '/home//a', '/home/\\', '/home/ a', '/home/\ufeffa', '//home/a', 'x/home/a', '/homes/a', '/home', '/mnt/c/home/a', '/mnt/x/users//home/z',
  ],
  'local-workspace-path': ['E:\\Document\\Ars\\x', 'e:/document/ars', 'E:\\Document\\Ars', 'E:\\Document\\Arsx', 'E:\\Document\\Ars_', 'E:\\Document\\Ars-', 'E:\\Document\\Ars名', 'E:\\Document\\Arſ', 'E:\\Document\\Ars1', 'E:\\Documents\\Ars', 'E:\\Document Ars', 'E:\\\\Document\\/Ars/', 'E:Document\\Ars', 'xE:\\Document\\Ars', 'E:\\Document\\Arsé'],
  'absolute-local-path': [
    ...['Applications', 'Library', 'Users', 'bin', 'etc', 'home', 'lib', 'mnt', 'opt', 'private', 'root', 'sbin', 'srv', 'tmp', 'usr', 'var', 'Volumes', 'dev', 'lib64', 'USR', 'uſr', 'proc'].flatMap((root) => [` /${root}/`, `/${root}`]),
    'D:\\', 'D:/', 'D:', 'D: \\', 'xD:\\', '1D:\\', '_D:\\', '-D:\\', '名D:\\', 'éD:/', 'x/etc/', '9/etc/', '_/etc/', './etc/', '名/etc/', '//etc/', '/etc//', 'https://example.com/etc/x', 'https://例え/etc/x', 'C:\\Users\\a と D:\\x', 'D:\\x と C:\\Users\\a', '/tmp/ と /home/a', '/home/a と /tmp/', 'E:\\Document\\Ars と D:\\', 'http://x', 'ab://x', 'a:/b',
  ],
  'environment-configuration': [
    '環境変数', '環境 変数', 'Environment Variable', 'environment  variable', 'environment variables', 'ENVIRONMENT VARIABLE', '.env', ' .env', 'x.env', '/.env', '\\.env', '.env.local', ' .env.', '.envx', '.env_', '.env-', '.env名', '.envſ', '.envK', 'x\n.env', 'x\r.env', 'x\u2028.env', 'x\u3000.ENV', 'x\u0085.env', '..env', '(.env)', '"/.env"', '.env.é',
    'process.env', 'process.env.X', 'process.environment', 'PROCESS.ENV', 'proceſſ.env', 'process .env', 'xprocess.env', 'process.env_', 'import.meta.env', 'import.meta.envs', 'import.metaxenv', 'importmeta.env', 'os.environ', 'os.environment', 'oſ.environ', 'os.env', 'getenv(', 'getenv \n\u3000(', 'getenv', 'getenv x(', 'GETENV(', 'getenvs(',
    '$env:PATH', '$ENV:a', '$env:1', '$env:', '$env:_', '$env:ſ', '$env:é', '%PATH%', '%a1_%', '%1a%', '%%', '%a b%', '%a%', '%a', '100%A%', '%A%B%', '%ſ%', '%K1%', '50%と60%', '5%a5%', '%é%', '%a\n%',
    ...['HOME', 'USERPROFILE', 'APPDATA', 'LOCALAPPDATA', 'USERNAME', 'COMPUTERNAME', 'CODEX_HOME', 'ANATOMIA_HOME', 'CLAUDE_CONFIG_DIR'].flatMap((name) => [name, `$${name}`, `x${name}`, `${name}_`]),
    'home', 'MY_HOME', 'HOMES', '名HOME名', '😀HOME', 'ſHOME', 'HOMEſ', 'HOME-HOME', 'x\nHOME\n', 'x\u2029HOME', 'CODEX_HOMEx HOME', 'ＨＯＭＥ', 'HOME.env',
  ],
  'local-runtime-endpoint': [
    'localhost', 'LocalHost:3000', 'localhost.', 'localhost.localdomain', 'localhosts', 'localhost-x', 'localhost_x', 'xlocalhost', '.localhost', '-localhost', '_localhost', '名localhost名', 'http://localhost/', 'localhost:', 'localhost:123456', 'localhost:80a', 'localhoſt',
    '127.0.0.1', '127.1', '127.0.0.1.5', '127.0.0.1.', '127.0.0.12345', '127.0.0.256', '127.0.0.255', '127.0.0.250', '127.0.0.260', '127.0.0.300', '127.0.0.199', '127.0.0.099', '127.0.0.99', '127.0.0.00', '127.00.0.1', '127.000.0.1', '127.256.0.1', '127.1.2', '127.1.2.3:80', '127.1.2.3-', '127.1.2.3x', '1127.0.0.1', '1.127.0.0.1', '127..0.1', '127.0.0.', '127.0.0.1名', '１27.0.0.1', '１２７.0.0.1', '127.249.250.251', '127.0.0.1/8', '127.0.0.1 127.0.0.1',
    '::1', '[::1]', '[::1]:8080', '[::1', '::1]', 'x::1', 'x[::1]', '::1x', '::1]x', '::11', '::1.', '::1-', ':::1', '1::1', '[[::1]]', 'fe80::1', '::1:2', '：：1',
  ],
  'personal-environment-context': ['個人環境', 'ローカル環境', '自分のPC', '自分のpc', '個人Pc', '手元のPC', '手元のＰＣ', '自分の PC', '開発機', '開発機械', 'マシン固有', 'ﾛｰｶﾙ環境', 'ローカル\n環境', '個人情報', 'マシンの固有', '共用PC', 'ローカル環境'.normalize('NFD')],
  r18: [
    'R18', 'r-18', 'R--18', 'R 18', 'R１８', 'PR180', 'R-1', '18禁', '１８禁', '成人向け', '成人', 'アダルト', 'ｱﾀﾞﾙﾄ', 'ポルノ', 'ポルノ'.normalize('NFD'), 'エロゲ', 'エロ', 'エロ画像', 'エロ動画', 'エロ漫画', 'エロい', '性的描写', '性的行為', '性的コンテンツ', '性的', '理性的行為', 'セックス', '性交', '可能性交換', '性器', '自慰', '淫乱', 'わいせつ', '猥褻',
    'porn', 'PORN', 'porns', 'xporn', 'porn_', 'porn-', '名porn名', 'éporn', 'pornography', 'pornographic', 'pornographics', 'pornograph', 'ſporn', 'pornK', 'hentai', 'hentais', 'nsfw', 'nſfw', 'NſFW', 'nsfw1', '(nsfw)', 'explicit sexual', 'Explicit Sexually', 'explicit  sexual', 'explicit ſexual', 'sexual intercourse', 'sexual_intercourse', 'ｎｓｆｗ',
  ],
  plain: ['', ' ', '\n', '普通の記事', 'Return to the home page at https://example.com/etc/reference.', 'price is 100% off', 'x'.repeat(5000), '。'.repeat(5000)],
};

const PROJECTS = [
  { kind: 'git_commit', ref: 'a', repo: 'https://github.com/LUDIARS/Secret-App.git?x=1#y' }, { kind: 'k', ref: 'r', repo: 'E:\\Document\\Ars\\Ergo\\' }, { kind: 'k', ref: 'r', repo: '渋谷モデル' }, { kind: 'k', ref: 'r', repo: 'ΟΔΟΣ' }, { kind: 'k', ref: 'r', repo: 'Straße.GIT' },
  { kind: 'k', ref: 'r', repo: 'a.b+c(d)[e]^$|{}*?' }, { kind: 'k', ref: 'r', repo: ' C++ ' }, { kind: 'k', ref: 'r', repo: 'Kſi' }, { kind: 'k', ref: 'r', repo: '😀app' }, { kind: 'k', ref: 'r', repo: null }, { kind: 'k', ref: 'r' }, { kind: 'k', ref: 'r', repo: '/' }, { kind: 'k', ref: 'r', repo: 'İx' }, { kind: 'k', ref: 'r', repo: 'ᾳΐﬅ' },
];
const KNOWN = [JSON.stringify(PROJECTS), JSON.stringify(PROJECTS.slice(0, 2)), '{oops', '[]', 'null', JSON.stringify([{ kind: 'k', ref: 'r', repo: 'Hidden' }, null]), JSON.stringify([{ kind: 'k', ref: 1, repo: 'Hidden' }])];
const projectTexts = [
  'Secret-App', 'secret-app', 'secretapp', 'xSecret-App', 'Secret-App2', 'Secret-App_', '_Secret-App', 'éSecret-App', '(Secret-App)', '😀Secret-App😀', '名Secret-App', 'Secret-App名', 'Secret-Appⅷ', 'Secret-App①', '\u0345Secret-App', 'Secret-App\u0301', 'Secret-App.git', 'Hidden', 'ergo ERGO', 'cogito ergosum ergo', 'Ergo と Secret-App', 'Ｅｒｇｏ',
  '渋谷モデル', '渋谷モデルの調整', '「渋谷モデル」', 'οδος', 'οδοσ', 'ΟΔΟΣ', 'ΟΔΟσ', 'STRASSE', 'STRAẞE', 'straße', 'A.B+C(D)[E]^$|{}*?', 'A.B+C(D)[E]^$|{}*', 'aXb+c(d)[e]^$|{}*?', 'c++', 'C++11', 'c++ x', 'KSI', 'ksi', 'kSI', '😀APP', 'xx😀app', 'i\u0307x', 'İX', 'ix', 'ıx', 'ιαΐst', 'ᾼΐﬆ', 'ᾳΐﬅ',
];
const SOURCES = [null, undefined, '', '[]', '{}', '"x"', 'null', '[{"kind":"k","ref":"r"}]', '[{"kind":"k","ref":"r","repo":null}]', '[{"kind":"k","ref":"r","repo":""}]', '[{"kind":"k","ref":"r","repo":"x"}]', '[{"kind":"k","ref":"r","repo":5}]', '[{"kind":"k"}]', '[[]]', '[{"kind":"k","ref":"r","repo":" /"}]',
  '[{"kind":"k","ref":"r","repo":".git"}]', '[{"kind":"k","ref":"r","repo":"?x"}]', '[{"kind":"k","ref":"r","repo":"x?a\\nb"}]', '[{"kind":"k","ref":"r","repo":"?a\\u2028b#c"}]', '[{"kind":"k","ref":"r","repo":"//\\\\"}]', ' [ ] ', '[1,]', '[{"kind":"","ref":"","repo":"x"}]'];

const TERMS = ['社外秘', 'Secret App', 'ＡＢＣ社', 'が'.normalize('NFD') + 'ん具', '㈱レム', 'é'.normalize('NFD') + 'clair', 'ﾊﾟﾝﾀﾞ', '---', ' ', '', 'ộ', 'İstanbul', '10km', 'foo_bar', '😀x', 'ﬁn'];
const termTexts = ['社外秘です', '社 外\u3000秘', '社-外_秘', '社\n外秘', '社外', 'SECRETAPP', 'ｓｅｃｒｅｔ－ａｐｐ', 's e c r e t a p p', 'secret.app', 'abc社', 'ABC 社', 'がん具', 'がん 具', 'かん具', '(株)レム', '㈱ﾚﾑ', 'ECLAIR', 'ÉCLAIR', 'E\u0301clair', 'パンダ', 'ハ\u309aンタ\u3099', 'パ\u3099ンダ', 'O\u0323\u0302', 'o\u0302\u0323', 'ọ\u0302', 'ô\u0323', 'ỘX',
  'İSTANBUL', 'i\u0307stanbul', 'istanbul', '１０㎞', '10 KM', 'FooBar', 'foo‐bar', 'foo–bar', 'foo\u00a0bar', 'foo\ufeffbar', 'foo\u200bbar', '前の文 😀😀Ｘ', 'FIN', 'fin', '長い前置き'.repeat(200) + 'foo bar', '\u0085foo bar'];

const random = makeRandom(20261225);
const PIECES = [...new Set([...Object.values(byRule).flat(), ...projectTexts, ...termTexts].filter((text) => text.length < 60))];
const GLUE = ['', '', ' ', '\n', '.', '-', '_', '/', '\\', ':', '@', '%', 'x', '1', '名', '😀', '\u3000', 'ſ', '\u0301', '\u3099'];
const mixed = () => Array.from({ length: 1 + random.int(5) }, () => random.pick(PIECES) + random.pick(GLUE)).join('');
// 文を途中で切ったり、1 文字だけ入れ替えたりして、境目を増やす
const broken = () => {
  const letters = [...mixed()];
  for (let count = random.int(4); count > 0; count -= 1) letters.splice(random.int(letters.length + 1), random.int(2), random.pick(GLUE));
  return letters.join('');
};
const LONG = 30_000; // Node 版の正規表現は、長さの 2 乗の時間がかかるものがある
const long = ['eyJ'.repeat(LONG / 40), '/'.repeat(LONG), 'C:' + '\\'.repeat(LONG), '%' + 'A'.repeat(LONG), 'a'.repeat(LONG) + '@', '@a.'.repeat(LONG / 20), 'getenv' + ' '.repeat(LONG), '0.'.repeat(LONG / 2), 'あ'.repeat(LONG) + 'ghp_' + 'a'.repeat(20), 'の記事'.repeat(LONG / 3) + 'secret app'];

const check = (title, body, more = {}) => ({ title, body, sources: null, terms: [], known: [], ...more });
export const checkSamples = [
  ...Object.values(byRule).flat().flatMap((text) => [check('題名', text), check(text, `前の行\n${text} 後ろ`)]),
  ...projectTexts.flatMap((text) => [check(text, `前 ${text}`, { known: KNOWN }), check('題名', text, { known: KNOWN.slice(1, 2) })]), ...SOURCES.map((sources) => check('題名', '本文', { sources, known: KNOWN })), check('Ergo', '/etc/ と Ergo', { sources: KNOWN[0], known: KNOWN }),
  ...termTexts.map((text) => check(text, `前の行 ${text}`, { terms: TERMS })), ...long.map((text) => check('題名', text, { terms: TERMS.slice(0, 3), known: KNOWN })),
  ...Array.from({ length: 6000 }, () => check(mixed(), broken(), { terms: TERMS, known: KNOWN, sources: random.pick(SOURCES) })),
];
