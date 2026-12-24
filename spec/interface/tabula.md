# tabula — Tabula への中継

文書の正本は Tabula にある。画面と、文書の読み取りだけを中継する。取り込みは [note.md](note.md)。正本は `native/server/src/tabula/`。仕組みは [local-tabula.md](../feature/local-tabula.md) と [切り出し仕様](../feature/tabula-extraction.md)。

## 共通

全部の口に当てはまる決まり (来てよい相手、本文の上限、`error` の形、停止中の答え) は [common.md](common.md) にある。
この文書の API に共通する項目は次のとおり。各節には、ここと違う所だけを書く。

| 項目 | 内容 |
|---|---|
| 版 | 1。項目の追加は互換、名前と意味の変更は互換でない |
| 認証と認可 | `同じ端末` のうえで、`手元の Tabula`。手元の Tabula を使う設定 (`MEMORIA_TABULA_MODE=local`、既定) のときは、同じ画面からの要求だけを通し、違えば 403 `local_tabula_only` |
| 使う相手 | `browser` (画面 `/ui/notes`) |
| `waitMs` | 10000 |
| 待ちの割り振り | どの口も Tabula に 1 回聞く。今の待ちは、中継が 20 秒、読み取りが 15 秒なので、9 秒へ縮める |

## tabula.place.read

| 項目 | 内容 |
|---|---|
| 目的 | 文書の画面を開く先を読む |
| 口 | `GET /api/tabula` |
| 副作用 | なし |
| `waitMs` | 1000 |

要求の項目は無い。

成功は `200 { url, mode }`。`mode` は `local` か `shared`。`url` は、手元なら Memoria の中の `/tabula/…` を、開いている画面の名前で絶対の URL にしたもの。

| `code` (今は HTTP の番号と `error`) | `retryable` | 条件 | 復旧 |
|---|---|---|---|
| 502 (理由の文) | 0 | `MEMORIA_TABULA_URL` などの設定が無いか、使えない | 設定を直す |

| 入力・状況 | 期待結果 |
|---|---|
| 設定が無い | 502 |

## tabula.page.list

| 項目 | 内容 |
|---|---|
| 目的 | 文書を一覧する |
| 口 | `GET /api/tabula/pages` |
| 副作用 | なし |

| 項目 | 型 | 必須 | 値域 |
|---|---|---|---|
| `offset` | 整数 | 任意 | 既定 0。0 以上 |
| `q` | 文字列 | 任意 | 200 文字で切る |

成功は `200` で、Tabula の `api/local/memoria/pages` (共有のときは `api/memoria/pages`) の応答をそのまま返す。形の正本は Tabula。

| `code` (今は HTTP の番号と `error`) | `retryable` | 条件 | 復旧 |
|---|---|---|---|
| 400 `invalid offset` | 0 | 整数でない | 直す |
| 502 (理由の文) | 1 | Tabula が答えない、2xx 以外、設定が無い | Tabula を確かめる |
| 503 `stopping` | 1 | 本体が止まる途中 | 起動してから出し直す |

| 入力・状況 | 期待結果 |
|---|---|
| Tabula が止まっている | 502 |

## tabula.page.read

| 項目 | 内容 |
|---|---|
| 目的 | 文書を一つ読む |
| 口 | `GET /api/tabula/pages/{id}` |
| 副作用 | なし |

要求の項目は無い。

成功は `200` で、Tabula の応答をそのまま返す。32 MiB まで。

| `code` (今は HTTP の番号と `error`) | `retryable` | 条件 | 復旧 |
|---|---|---|---|
| 400 `invalid id` | 0 | 英数字と `_`、`-` の 100 文字までではない | 直す |
| 502 (理由の文) | 1 | Tabula が答えない、2xx 以外、設定が無い | Tabula を確かめる |
| 503 `stopping` | 1 | 本体が止まる途中 | 起動してから出し直す |

| 入力・状況 | 期待結果 |
|---|---|
| 無い文書 | 502 `Tabula の取得に失敗しました (404)`。404 で返すように直す |

## tabula.open

| 項目 | 内容 |
|---|---|
| 目的 | 編集の画面へ送る |
| 口 | `GET /tabula` |
| 副作用 | なし |
| `waitMs` | 1000 |

要求の項目は無い。

`302` で `/tabula/` へ送る。

| 入力・状況 | 期待結果 |
|---|---|
| いつでも | 302 |

## tabula.relay.read

| 項目 | 内容 |
|---|---|
| 目的 | 編集の画面のファイルと、文書の API の読み取りを中継する |
| 口 | `GET /tabula/{path:*}` |
| 副作用 | なし |

| 項目 | 型 | 必須 | 値域 |
|---|---|---|---|
| `path` | 文字列 | 必須 | `index.html` と、階層の無い `.js`、`.css`。`api/session`。`api/local/pages` と、その下の `<番号>`、`snapshot`、`history`、`comments` |

Tabula の状態の番号と本文を返す (64 MiB まで)。`content-type` と `etag` だけを写し、`no-store`、`nosniff`、CSP を付ける。取り込んだページの写し (`…/snapshot`) は、台本も通信も許さない CSP にする。`api/session` には `mode: "local"` と `loginAvailable: false` を足す。Cookie と鍵は渡さない。

| `code` (今は HTTP の番号と `error`) | `retryable` | 条件 | 復旧 |
|---|---|---|---|
| 404 `local_tabula_disabled` | 0 | 共有の Tabula を使う設定 | `tabula.place.read` の `url` を開く |
| 404 `tabula_route_not_found` | 0 | 表に無い path | 使わない |
| 502 `Tabula に接続できません` | 1 | Tabula が答えない | Tabula を確かめる |
| 503 `stopping` | 1 | 本体が止まる途中 | 起動してから出し直す |

| 入力・状況 | 期待結果 |
|---|---|
| `/tabula/api/local/pages` | 文書の一覧 |
| `/tabula/api/admin` | 404 |

## tabula.relay.write

| 項目 | 内容 |
|---|---|
| 目的 | 文書の作成、変更、削除、コメントを中継する |
| 口 | `POST /tabula/{path:*}`、`PUT /tabula/{path:*}`、`DELETE /tabula/{path:*}`、`PATCH /tabula/{path:*}` |
| 副作用 | Tabula の文書を変える |

| 項目 | 型 | 必須 | 値域 |
|---|---|---|---|
| `path` | 文字列 | 必須 | `api/local/pages` とその下だけ。`PATCH` はどの path でも 404 |
| `Origin` | 見出し | 必須 | 開いている画面と同じ出所 |
| `If-Match` | 見出し | 任意 | Tabula へ渡す。食い違えば Tabula の番号を返す |
| 本文 |  |  | 12 MiB まで。1 MiB を超える分は `同じ端末` だけ |

Tabula の状態の番号と本文を返す。

| `code` (今は HTTP の番号と `error`) | `retryable` | 条件 | 復旧 |
|---|---|---|---|
| 403 `origin_required` | 0 | `Origin` が無い | 画面から送る |
| 404 `tabula_route_not_found`、`local_tabula_disabled` | 0 | 読み取りと同じ | 同じ |
| 502 `Tabula に接続できません` | 1 | 答えが無い。書けたかは分からない | 読み直して確かめてから、`If-Match` を付けて出し直す |
| 503 `stopping` | 1 | 本体が止まる途中 | 起動してから出し直す |

| 入力・状況 | 期待結果 |
|---|---|
| 古い `etag` で書く | Tabula の 412 がそのまま返る |
