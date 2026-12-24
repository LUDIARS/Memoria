# health — 死活、メモリ、紹介、失敗の記録の API

ほかのサービスが Memoria を見張り、見つけるための口と、失敗した要求の記録を読む口。
失敗の記録の仕組みは [feature/error-log.md](../feature/error-log.md) にある。
死活の口の約束は AIFormat の [`RULE_SRE.md`](https://github.com/LUDIARS/AIFormat/blob/main/RULE_SRE.md) の 2 章が正本である。

## 共通

全部の口に掛かる決まりは [common.md](common.md) にある。この文書の口には、特に書かなければ次が当てはまる。

| 項目 | 内容 |
|---|---|
| 版 | [common.md](common.md#運び方と版) |
| 認証と認可 | [`同じ端末`](common.md#来てよい相手)。資格は要らない |
| `waitMs` | 1000 |
| 同時に進める数 | サービス全体の糸 (8 本) に従う。8 本とも待っている間は、死活の口も答えない |

全部の口が単発で、副作用は無い。

## health.read

`GET /api/health`。単発、副作用なし。本体が答えられるかと、動いている版を返す。使う相手は `excubitor`。

| 応答 | 型 | 内容 |
|---|---|---|
| `ok` | 真偽 | いつも `true` |
| `status` | 文字列 | いつも `ok`。前の版の受け手のために残している |
| `service` | 文字列 | いつも `memoria-server`。Excubitor の catalog の `code` と同じ |
| `version` | 文字列 | 起動したときに決めた版 |

- 応答は起動のときに作り、要求のたびに DB、ファイル、ほかのサービスを見ない。中の働きが止まっていても `ok` は `true` になる。
- `version` は `EXCUBITOR_SERVICE_VERSION`、`MEMORIA_SERVICE_VERSION`、`npm_package_version`、`package.json` の順に探し、
  どれも無ければ `0.0.0+unversioned` にする。Excubitor はこの値を、版が分からないものとして扱う。
- Excubitor は 30 秒ごとにこの口を呼び、1 秒待つ。2xx で答えれば動いているとみなし、`version` をディスクの版と比べる。

| 入力・状況 | 期待結果 |
|---|---|
| この端末から `127.0.0.1` で呼ぶ | 200 と上の 4 項目 |
| Tailscale の別の端末から呼ぶ | `403 same-machine access required` |

## metrics.memory.read

`GET /api/metrics/memory`。単発、副作用なし。本体が使っているメモリを返す。

応答は `rss` (バイト数の整数) だけ。C++ には JavaScript のヒープが無いので、`heapUsed` などは返さない。
OS から読めなければ `500 memory usage is not available`。

Excubitor は、catalog の `memory.metrics_url` にこの口を書いたサービスだけを読む。無い項目は空として扱う。
Memoria の `excubitor.catalog.yaml` には、まだ書いていない。

## corpus.manifest.read

`GET /.well-known/corpus-service.json`。単発、副作用なし。Corpus が、このサービスの名前と、読める一覧の口を知るために読む。使う相手は `corpus`。

| 応答 | 型 | 内容 |
|---|---|---|
| `service`、`displayName` | 文字列 | `memoria` と `Memoria` |
| `version` | 文字列 | `0.1.0` に決め打ち。動いている版は [health.read](#healthread) で読む |
| `corpusApi` | 整数 | 紹介の形の版。1 |
| `health` | 文字列 | Corpus が死活を確かめる path。`/api/server/info` |
| `data[]` | 配列 | `id`、`title`、`path`、`scope`。`scope` は、人に見せてよいものが `multi`、手元だけのものが `local` |
| `panels` | 配列 | いつも空 |
| `auth` | 文字列 | `none` |

`data` は次の 9 つ。`bookmarks`、`dictionary`、`dig`、`domains` が `multi`、`diary`、`weekly`、`meals`、`locations`、`activity` が `local`。

| 入力・状況 | 期待結果 |
|---|---|
| Corpus が同じ端末から読む | 200。`service` は `memoria` |

## error-log.read

`GET /api/error-log`。単発、副作用なし。4xx と 5xx で答えた要求を、新しい順に 200 件まで返す。使う相手は `browser`。

応答は `items[]`。

| 項目 | 型 | 内容 |
|---|---|---|
| `id` | 整数 | 記録の番号 |
| `occurred_at` | 文字列 | UTC の `YYYY-MM-DDTHH:MM:SS.sssZ` |
| `method` | 文字列 | 12 字まで |
| `path` | 文字列 | query を除いた path。500 字まで。英数字と `_`、`-` が 40 字以上続く所は `:id` に替える |
| `status` | 整数 | 400 以上 |

- 残すのは新しい 500 件まで。本文、query、頭、失敗の理由は残さない。
- この口への要求の失敗は記録しない。画面が中で呼んだ口の失敗は、その口の path で記録する。
- 記録に失敗しても、元の応答は変わらない。

| 入力・状況 | 期待結果 |
|---|---|
| 無い口を `GET /api/none?key=a` で呼んだ後に読む | `path` が `/api/none`、`status` が 404 の行が先頭にある |
