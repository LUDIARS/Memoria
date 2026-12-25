# line — LINE の API

LINE への送信と、Concordia が中継する LINE の会話。仕組みは [feature/line-relay.md](../feature/line-relay.md) と
[feature/home-presence-notify.md](../feature/home-presence-notify.md) にある。

この二つは別の仕組みで、設定も分かれている。送信は、Memoria が LINE の鍵を持って直接送る。会話は、Concordia が LINE とやり取りし、
Memoria は返事の中身だけを返す。

## 共通

全部の口に掛かる決まりは [common.md](common.md) にある。この文書の口には、特に書かなければ次が当てはまる。

| 項目 | 内容 |
|---|---|
| 版 | [common.md](common.md#運び方と版) |
| 認証と認可 | [`同じ端末`](common.md#来てよい相手) と [`鍵 admin`](common.md#来てよい相手) の両方 |
| 使う相手 | `browser` (設定の画面) |
| `waitMs` | 1000 |
| 同時に進める数 | サービス全体の糸 (16 本) に従う |

`POST` と `PUT` は、本文を使わない口でも `Content-Type: application/json` が要る。

## line.settings.read

`GET /api/line/settings`。単発、副作用なし。応答は、鍵があるかの `token_set` と、送り先の ID の `to` (無ければ空)。鍵そのものは返さない。

## line.settings.update

`PUT /api/line/settings`。単発、副作用あり。

| 要求 | 型 | 必須 | 値域 |
|---|---|---|---|
| `token` | 文字列 | 任意 | LINE の鍵。空なら変えない |
| `clearToken` | 真偽 | 任意 | `true` なら鍵を消す。`token` より優先する |
| `to` | 文字列 | 任意 | `U`、`C`、`R` のどれかと、小文字の 16 進 32 桁。空にすると消える |

応答は `ok: true`、`token_set`、`to`。`to` の形が違えば、鍵も含めて何も変えず、`400` で `{ "ok": false, "error": "<文>", "reason": "<文>" }` を返す。`error` と `reason` は同じ文。

## line.test.send

`POST /api/line/test`。設定した送り先へ、試しの文を 1 通送る。

| 項目 | 内容 |
|---|---|
| 答え方 | チェーン。LINE の応答を最長 10 秒待つ |
| 副作用 | LINE のトークに 1 通届く |
| `timeoutMs` | 12000 |
| `durable` | `true` |
| 同時に進める数 | 1 つ。二つ目は[相乗り](common.md#相乗り)する |

```text
line-test
└─ push        LINE へ送る
```

| 単位 | `after` | 必須 | 結果 | 失敗の理由 | 実行する所 | 目安の時間 |
|---|---|---|---|---|---|---|
| `push` | - | 必須 | `status:整数` | `line-refused` (再試行不可、`none`)、`line-unreachable` (再試行可、`unknown`) | LINE の API | 1 秒、上限 10 秒 |

深さは 2、単位は 2。要求の項目は無い。成功の `data` は `{ "ok": true }`。鍵か送り先が無ければ `MEMORIA_CONFLICT` (`retryable` 0) で断る。根の失敗は `child-failed`。

| 入力・状況 | 期待結果 |
|---|---|
| LINE が 1 秒以内に受ける | `succeeded` の応答一つ |
| LINE が遅い | 1 秒で `pending`、終わると push で終端が届く |
| LINE が鍵を断る | `push` は `failed` (`line-refused`)、根は `failed` |

切り替え: `ctx` が無ければ、終わるまで答えない。応答は `ok` と `reason` (だめなら `error` も) で、LINE が断ったときと設定が足りないときは `409`、LINE につながらないときは `502`。
相手は画面 (`ui/settings/home_screens.cpp`) だけ。

## line.webhook.receive

Concordia が振り分けた LINE のイベントを受け、返事の中身を返す。

| 項目 | 内容 |
|---|---|
| 目的 | Concordia が、Memoria 宛ての発言とボタンを渡し、LINE へ返す文を受け取る |
| 口 | `POST /api/integrations/line/webhook`。チェーン |
| 認証と認可 | [`同じ端末`](common.md#来てよい相手) と、`Authorization: Bearer <中継の鍵>`。`鍵 admin` は要らない |
| 副作用 | トークをつなぐ、確認待ちを作る、Actio にタスクを足す、今日の日記にメモを足す |
| 使う相手 | `concordia` |
| `timeoutMs` | 620000。イベント 20 件 × 30 秒に、読み書きの分を足した |
| `durable` | `true` |
| 同時に進める数 | 同じトークは、届いた順に 1 つずつ。全体では 4 つまで。超えたら `CHAIN_BUSY`。中身の違う要求なので、相乗りはしない |

| 要求 | 型 | 必須 | 値域 |
|---|---|---|---|
| `events` | 配列 | 必須 | LINE の webhook のイベント。本文の全体で 256 KiB まで |

読むのは、文字の `message`、`postback`、`follow`、`join`、`leave`、`memberLeft`、`memberJoined`。ほかの種類、`source` か `replyToken` の無いものは、断らずに飛ばす。
知らない項目 (`destination` など) は読まない。

### チェーンの形

```text
line-relay
├─ event   key=1                     1 件目に答える
├─ event   key=2   after key=1       2 件目に答える
└─ …                                 届いた順に、20 単位まで
```

| 単位 | `after` | 必須 | 結果 | 失敗の理由 | 実行する所 | 目安の時間 |
|---|---|---|---|---|---|---|
| `event` × イベントの数 (20 まで。多ければ、1 単位に何件かずつ) | 前の `event` | 任意 | `events:整数, replies[]` | `actio-unavailable` (再試行可、`none` か `unknown`)、`storage-failed` (再試行可、`none`) | 自分 (DB)。タスクだけ `actio` | DB だけなら 1 秒、タスクは上限 30 秒 |

- 深さは 2、単位は最大 21。イベントは届いた順に進める。「つなぐ」の後の発言が、つながった後のものとして扱われるため。
- タスクの上限 30 秒は、Actio への 15 秒の要求 2 回分。
- `replies[]` は、その単位の返事。形は根の `data` と同じ。受けた発言の本文と、鍵は入れない。
- できなかったイベントも、「うまくできませんでした」などの返事を持って `failed` になる。

### 応答とエラー

成功の `data` は次の形。`pending` の間は入れない。先に終わったイベントの返事は、その単位の結果の `replies` から取る。

| 応答 | 型 | 内容 |
|---|---|---|
| `replies[]` | 配列 | `replyToken` と `messages[]`。返事の無いイベントは載せない。同じ `replyToken` は初めの一つだけ |
| `linked` | 真偽 | 「つなぐ」が成功したときだけ `true` で入る |
| `unlinked` | 真偽 | 抜けたトークとのつながりを消したときだけ `true` で入る |

`messages[]` は LINE の文字の形で、2,000 字まで。確かめるボタンは `quickReply` に入り、`data` は `mm:yes:<番号>` か `mm:no:<番号>`。
ボタンは 30 分で切れ、一度だけ使える。タスクを足せたか分からないときは、同じ番号のボタンをもう一度返す。
もう一度「はい」を押しても、Actio は同じ番号の 2 回目を足さないので、タスクは二つにならない。`ctx` が無ければ、Actio を待つのは一回の受け取りの全部で 4 秒まで。

| 今の応答 | `code` | `retryable` | 条件 | 復旧 |
|---|---|---|---|---|
| `503 integration_not_configured` | `MEMORIA_NOT_CONFIGURED` | 0 | 中継の鍵を作っていない | [作る](#linerelaytokenissue) |
| `401 relay_token_rejected` | `MEMORIA_UNAUTHENTICATED` | 0 | 鍵が無い、違う | Concordia に入れた鍵を直す |
| `400 bad_request` | `MEMORIA_INVALID_ARGUMENT` | 0 | 読めない JSON、`events` が配列でない、256 KiB を超えた | 要求を直す |
| `500 line_relay_failed` | - | - | イベントを順に読む前に失敗した。一件の失敗は、そのイベントに「うまくできませんでした」と返し、ほかの返事は残す | 時間を置いて送り直す |

| 入力・状況 | 期待結果 |
|---|---|
| つないだトークの「にっき 散歩した」 | 確かめるボタンの付いた返事。まだ日記には書かない |
| 「はい」を押し、Actio が遅い | 1 秒で `pending`。タスクが足されると、返事が push で届く |
| 知らないコードの「つなぐ 123456」 | `replies` は空、`linked` は入らない |
| 2 件目で Actio が落ちている | 2 件目は `failed`、根は `succeeded`。1 件目の返事は届く |

### 切り替え

| 項目 | 内容 |
|---|---|
| 今の口 | 同じ path。全部のイベントに答え終わるまで返さない |
| 今の相手 | Concordia (`src/line-webhook/`)。接続から応答の終わりまで 5 秒で打ち切り、送り直さない。送り先の URL は Concordia の設定 `services.line_webhook_targets` にあり、`/api/integrations/line/webhook` を書く。`/integrations/line/webhook` は 404 になる |
| 変わること | Actio を待つ間も、先に終わったイベントの返事が単位の結果で届く |
| 並べて動かす間 | Concordia が新しい運び方に替わるまで今の応答を残す |

## line.relay.read

`GET /api/line/relay`。単発、副作用なし。応答は、中継の鍵があるかの `token_set` と、つないだトークの数の `linked_talks`。

## line.relay.token.issue

`POST /api/line/relay/token`。単発、副作用あり。中継の鍵を作る。前の鍵は、その時点で使えなくなる。

応答は [line.relay.read](#linerelayread) と同じ項目と、鍵の全体の `token`。全体を返すのはこの応答だけで、Memoria にはハッシュだけが残る。

## line.relay.token.delete

`DELETE /api/line/relay/token`。単発、副作用あり。中継の鍵を消す。つないだトークは残る。応答は [line.relay.read](#linerelayread) と同じ。

## line.relay.code.issue

`POST /api/line/relay/link-code`。単発、副作用あり。トークをつなぐための 6 桁のコードを作る。

応答は `code` と `expires_at` (UTC の ISO)。10 分で切れ、一度だけ使える。作り直すと、まだ使っていない前のコードは使えなくなる。
