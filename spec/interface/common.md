# common — 全部の口に共通の決まり

Memoria の API に共通する決まりの正本。領域ごとの文書は、ここと違う所だけを書く。
書式は AIFormat の [`FORMAT_API.md`](https://github.com/LUDIARS/AIFormat/blob/main/FORMAT_API.md) に従う。
正本の実装は C++ の版 (`native/server/src`)。口の一覧は [README.md](README.md) にある。

## 運び方と版

| 項目 | 内容 |
|---|---|
| 運び方 | HTTP/1.1 と JSON。画面、Chrome の拡張、MCP、フック、ほかのサービスが、同じ口を使う |
| 版 | 番号は無い。項目を足すのは互換、項目の意味・型・名前の変更と削除は互換でない。受け手は、知らない項目を無視する |
| path | 末尾の `/` は別の path になる。`GET` の口は `HEAD` にも答える |
| 文字 | UTF-8。壊れた文字は U+FFFD に置き換えて読む |
| 時刻 | 項目ごとの表に書く。DB の `created_at` などは UTC の `YYYY-MM-DD HH:MM:SS`、送り手が書いた時刻は受け取った字面のまま返る |
| 日付 | `YYYY-MM-DD` の形だけを見る。`2026-02-31` のような、ありえない日付は断らない |
| 数の指定 | path と query の数は JavaScript の `Number()` と同じ読み方をする。読めない番号は「見つからない」と同じ扱いになる |
| 規定時間 | `waitMs` は、特に書かなければ 1000。宣言であり、計った値ではない |

query の数は、読めなければ `400` で `<名前> must be a number` を返す。空なら、付けないのと同じになる。
`limit` と `offset` は 0 以上の整数だけを受け、負の数と小数は `400`、`limit` は 10000 で止める。`limit=0` は既定の値になる口が多い。
自分の決まりで読む口 (本、横断検索、LLM の使用量、開発の量、Tabula、駅の検索) は、その口の節に書く。

JSON の本文が要る口に、読めない JSON やオブジェクト以外を渡すと、多くの口は空のオブジェクトとして扱い、
必須の項目が無いときの応答になる。違う口は、その口の節に書く。

## 来てよい相手

全部の口は、まず「既知の端末」の判定を通る。そのうえで、口ごとに次のどれかが掛かる。
利用者は一人という前提で、だれが呼んだかは区別しない。

| 名前 | 通すもの | 断るとき | 実装 |
|---|---|---|---|
| `既知の端末` | この端末か、同じ Tailscale の端末から、この端末の名前 (`*.ts.net`、公開用の名前も) で来た要求。よそのページが起こした要求は断る。Chrome の拡張は、loopback に直接来たときだけ通す | `403 {"error":"same-machine access required"}` | `http/same_machine.hpp` の `is_known_source` |
| `同じ端末` | この端末から、この端末の名前で来た、同じ出所の要求。`Origin` が無い要求 (コマンド、フック、ほかのサービス) も通す。Chrome の拡張のように `Origin` が違う要求は断る。ただし [extension.md](extension.md#拡張が呼ぶ口) の 5 つの口は、`鍵 bookmark` を付けた、この端末の拡張も通す | 同上。応答に `cache-control: no-store` が付く | `http/route_table.hpp` の `same_machine_only` |
| `鍵 bookmark` | loopback に直接来た同じ出所の要求か、`X-Memoria-Bookmark-Token` が合う要求 | `403 {"error":"bookmark authorization required"}` | `http/scoped_access.hpp` |
| `鍵 admin` | loopback に直接来た同じ出所の要求か、`X-Memoria-Admin-Token` が合う要求 | `403 {"error":"admin authorization required"}` | 同上 |
| `手元の Tabula` | 手元の Tabula を使う設定のときだけ、`同じ端末` に加えて、よそのページから来ていないこと | `403 {"error":"local_tabula_only"}` | `tabula/local_access.hpp` |

- 2 つの鍵に同じ値を入れると、どちらの鍵も使えなくなる。鍵の置き場所は [security-boundaries.md](security-boundaries.md) にある。
- `鍵 bookmark` と `鍵 admin` の口は、`POST`、`PATCH`、`PUT` の `Content-Type` が `application/json` でなければ
  `415 {"error":"application/json required"}` を返す。再要約の口だけは問わない。
- 判定の順は、既知の端末、本文の大きさ、口ごとの条件、本文の中身とする。

## 大きさ

| 対象 | 上限 | 超えたとき |
|---|---|---|
| 要求の本文 | 1 MiB。大きくする口は、その口の節に書く | `413` と文字の `Payload Too Large` |
| JSON の深さ | 256 | 読めない JSON と同じ扱い |
| 応答の本文 | 決めていない。一覧の口は件数で抑える | - |

16 MiB より大きな本文を受ける口 (取り込みなど) は、本文を読む前に `同じ端末` を確かめる。

## エラー

| 場面 | 状態 | 本文 |
|---|---|---|
| 口が断った、対象が無い、相手のサービスが失敗した | 口ごとの 4xx か 5xx | `{ "error": "<文>" }`。項目を足す口もある |
| 口が無い | 404 | 文字の `404 Not Found` |
| 本文が大きすぎる | 413 | 文字の `Payload Too Large` |
| 口の中で予期しない失敗が起きた | 500 | 文字の `Internal Server Error`。理由は応答に出さず、記録にだけ残す |
| 本体が止まるところ | 503 | `{ "error": "stopping" }` |

- 口の中で待っている相手 (LLM、外のサービス) が多く、待つ口の枠 (8) が埋まっていると、`503` と `Retry-After: 5` を返す。時間を置いて送り直す。
- `error` は人が読む文で、機械で見分けるための `code` と、送り直せるかを示す `retryable` は無い。
- 4xx と 5xx は、全部を [`error-log.read`](health.md#error-logread) の記録に残す。残すのは method、path、状態だけとする。
- 送り直しは、`GET` と、「同じ要求を重ねても一つになる」と書いた口だけにする。ほかの口は、対象を読み直してから決める。

## 仕事を頼む口

`{ "queued": true }` のように答える口は、仕事を列に積んだことだけを返す。

- 列は種類ごとに一本で、一つずつ順に動く。積める数の上限は無い。列の中身は本体の中だけにあり、再起動で消える。
  再起動の後に積み直すものは、その口の節に書く。
- 進み具合は `GET /api/queue/items` か、対象の `status` を読んで確かめる。終わりを知らせる push は無い。
- 要求を処理する糸は 16 本。LLM や外の取得を待つ口は、合わせて 8 つまでしか糸を使えない (`http/waiting_limit.hpp`、一覧は `waiting_routes.cpp`)。
  9 つ目は待たせずに `503` で断るので、死活の口はいつも答えられる。チェーンで始めた要求は規定時間で答えるので、この数に入れない。

一覧で `チェーン` と書いた口は、進み具合と結果を受け取る形でも始められる。始め方、読み方、取り消し方は [chain.md](chain.md) にある。
`チェーン (運び方は未確定)` と書いた口は、
[ステートフルプロセスチェーン](https://github.com/LUDIARS/AIFormat/blob/main/protocol/stateful-process-chain.md) に移す候補で、まだ定義だけがある。
どちらも、画面が切り替わるまでは今の動きを残し、「切り替え」の表に書く。

チェーンの節では、次を共通の値とする。違うときは、その節に書く。

| 項目 | 値 |
|---|---|
| `waitMs` | 1000 |
| `retainMs` | 3600000 |
| `cancel` | `cooperative`。LLM の子プロセスと外の取得は、本体が止まるときと同じ印で打ち切れる |
| 版 | 1 |

### 相乗り

同じ対象の仕事が動いているときに、別の `chain` で同じ仕事を頼まれたら、仕事を増やさず、動いている仕事の進み具合と結果を、
二つ目のチェーンの単位としても返す。二つ目の `timeoutMs` は、二つ目を受け付けた時から数える。二つ目だけを取り消しても、
初めのチェーンが残っている間は仕事を止めない。今の口や時計から始まった仕事にも相乗りでき、その仕事はチェーンを取り消しても続く。同じ `chain` と `call` の送り直しは、プロトコルの「同じ要求の識別」に従う。

### チェーンの口が拒否するときの `code`

| `code` | `retryable` | 条件 |
|---|---|---|
| `MEMORIA_INVALID_ARGUMENT` | 0 | 要求の項目が、型、必須、値域に反する |
| `MEMORIA_UNAUTHENTICATED` | 0 | 鍵が無い、違う |
| `MEMORIA_FORBIDDEN` | 0 | [来てよい相手](#来てよい相手)でない |
| `MEMORIA_NOT_FOUND` | 0 | 対象が無い |
| `MEMORIA_CONFLICT` | 0 | 対象の状態が、その仕事を受けられない |
| `MEMORIA_NOT_CONFIGURED` | 0 | 要る設定か、送り先が無い |
| `CHAIN_BUSY` | 1 | 同時に進める数の上限 |

HTTP の状態は、上から `400`、`401`、`403`、`404`、`409`、`409`、`429`。口の節には、その口に固有の条件だけを書く。

## 応答の頭

- 全部の応答に、`x-content-type-options: nosniff`、`x-frame-options: SAMEORIGIN`、`referrer-policy: no-referrer` などを付ける。
- Chrome の拡張から loopback に来た要求にだけ、その出所を `access-control-allow-origin` に入れる。ほかの出所には付けない。
- `OPTIONS` の `/api/*` には 204 で答える。許す method は `GET,POST,PATCH,DELETE,OPTIONS` で、`PUT` は入っていない。
