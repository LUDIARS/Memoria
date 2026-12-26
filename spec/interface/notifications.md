# notifications — 他サービスからの個人宛て通知

Actio などのサービスが、個人タスクの通知を Memoria 経由で配るための入口。配送は WebPush ([push.md](push.md)) に任せる。
Alexa への通知は C++ の版に移していないので、応答の `alexa.status` はいつも `disabled` になる。

## 共通

全部の口に当てはまる決まり (来てよい相手、本文の上限、`error` の形、停止中の答え) は [common.md](common.md) にある。
この文書の API に共通する項目は次のとおり。各節には、ここと違う所だけを書く。

| 項目 | 内容 |
|---|---|
| 版 | 1。項目の追加は互換、名前と意味の変更は互換でない |
| 認証と認可 | `同じ端末` |
| 使う相手 | `actio` (`cpp/areas/team/` の通知の送り出し) |
| `waitMs` | 1000 |

## notification.send

| 項目 | 内容 |
|---|---|
| 目的 | ほかのサービスの出来事を、登録した全部の端末に知らせる |
| 口 | `POST /api/notifications` |
| 答え方 | [チェーン](chain.md)。サービス間の接続では、受けてすぐ一度だけ答える |
| 副作用 | 端末に通知を出す。先が 404 か 410 を返した登録は無効にする |
| `timeoutMs` | 90000。[`push.test`](push.md#pushtest) と同じ |
| `retainMs` | 3600000 |
| `durable` | `true`。受けた通知と、送った端末を残す |
| `cancel` | `cooperative`。送り始めた端末には届く |
| 同時に進める数 | 16。超えたら `CHAIN_BUSY` |

### 要求

| 項目 | 型 | 必須 | 値域 |
|---|---|---|---|
| `title` | 文字列 | 必須 | 空白を除いて 1 文字以上、200 文字以内 (UTF-16) |
| `body` | 文字列 | 任意 | 2000 文字以内 |
| `url` | 文字列 | 任意 | `/` で始まるパス (`//` は不可) か、http(s) の URL。既定 `/` |
| `tag` | 文字列 | 任意 | 1〜128 文字。端末の中で同じ通知をまとめる。省くと `source:event:task_id` |
| `source` | label | 必須 | 送り元のサービス。例 `actio` |
| `event` | label | 任意 | 例 `task.completed` |
| `task_id` | label | 任意 | 送り元のタスクの ID |
| `request_id` | label | 任意 | 送り元の要求の番号。出し直しでは同じ値を付ける。今の口だけが使い、チェーンでは `chain` がこの役をする |

### チェーンの形

```text
notification
└─ send × 端末の数 (並列 8)   一つの端末へ送る
```

| 単位 | `after` | 必須 | 結果 | 失敗の理由 | 実行する所 | 目安の時間 |
|---|---|---|---|---|---|---|
| `send`。`key` は端末の `id` | - | 任意 | - | `revoked` (先が 404 か 410 を返したので、登録を無効にした。再試行不可)、`refused` (2xx 以外。再試行可)、`unreachable` (再試行可)、`invalid-subscription` (再試行不可) | 自分から、端末のブラウザの通知サービス | 0.3 秒、上限 8 秒 |

- 深さは 2。要求の形は、受ける前に確かめて断る。
- 端末は並列に 8 台ずつ送る。一つ失敗しても、ほかの端末は止めない。
- 全部の端末で失敗しても根は `succeeded` にする。届いた数は `sent` で分かる。
- 同じ `chain` の要求が 2 回来ても、通知は 1 回だけ出す。再起動しても 1 日は覚えている。

### ほかのサービスから

[サービス間の接続](service-link.md#呼ばれる操作)の `0x0e05`。要る権限は `notification:write`。項目は上と同じで、`title`、`source`、`request_id` が必須。

- 送り終わるのを待たずに `{ "state": "pending" }` を答える。同じ `request_id` を送り直すと、送らずに今の姿を答える。
- `state` は `pending`、`succeeded`、`failed` (途中で本体が止まった。送り直しても出さない)、`expired` (終わって 1 時間を過ぎた)。`succeeded` のときは `sent` と `revoked` も入る。
- `request_id` はサービスごとに見分ける。同じ値で中身が違えば `MEMORIA_INVALID_ARGUMENT`。1 日を過ぎた値は忘れるので、出し直しは 1 日の中で行う。

### 応答とエラー

label は、1〜128 文字の英数字と `.` `_` `:` `-`。

成功の `data` は `sent:整数, revoked:整数, errors:{ id, status, message }[]`。

| `code` (今は HTTP の番号と `error`) | `retryable` | 条件 | 復旧 |
|---|---|---|---|
| 400 `body must be a JSON object` | 0 | 本文がオブジェクトでない | 要求を直す |
| 400 `title is required`、`title must be at most 200 characters` | 0 | `title` が空か長い | 同じ |
| 400 `body must be a string`、`body must be at most 2000 characters` | 0 | `body` の型か長さ | 同じ |
| 400 `url must be a relative path or an http(s) URL` | 0 | `javascript:` などの URL | 同じ |
| 400 `tag must be 1-128 characters` | 0 | `tag` の長さ | 同じ |
| 400 `source is required`、`… must be 1-128 characters of letters, digits, …` | 0 | label の形 | 同じ |
| `CHAIN_BUSY` | 1 | 受け付けの上限 | 時間を置いて、同じ `chain` で出し直す |

### 状態と受け入れケース

固有の状態は無い。受付、読み直し、取消、期限は「ステートフルプロセスチェーン」の「状態と操作」に従う。

| 入力・状況 | 期待結果 |
|---|---|
| 端末が 2 台で、両方すぐ届く | `succeeded`。`sent` は 2 |
| 1 台が答えない | 1 秒で `pending`。届いた端末の `send` は `succeeded`。残りは push で届く |
| 1 台が 410 を返す | その登録を無効にし、`revoked` は 1。根は `succeeded` |
| 同じ `chain` をもう一度送る | 通知は増えない |
| 端末が無い | `sent` は 0 で `succeeded` |
| ほかのサービスが、同じ `request_id` を 2 回送る | 通知は 1 回。2 回目は今の姿を答える |

### 切り替え

| 項目 | 内容 |
|---|---|
| 今の口 | `202 { ok, push: { sent, revoked, errors }, alexa: { status: "disabled" } }`。端末 8 台ずつ並べて送り、1 台 8 秒までで答える。Actio は 10 秒で諦めて出し直すので、それより先に答える。`request_id` が受け取り済みなら、送らずに `202 { ok, duplicate: true }`。番号は新しい 1000 個を覚え、再起動で忘れる |
| 今の相手 | `actio` |
| 変わること | 1 秒以内に答えが返る。再起動しても、同じ要求を 2 回送らない |
| 並べて動かす間 | 呼ぶ側がすべて新しい口へ移るまで、今の口を残す。消す前に、このサービスの持ち主に確かめる |
