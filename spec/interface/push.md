# push — Web Push API

端末 (ブラウザ、PWA) への WebPush の登録と送信。正本は `native/server/src/push/`。通知そのものを作る口は [notifications.md](notifications.md)。

## 共通

全部の口に当てはまる決まり (来てよい相手、本文の上限、`error` の形、停止中の答え) は [common.md](common.md) にある。
この文書の API に共通する項目は次のとおり。各節には、ここと違う所だけを書く。

| 項目 | 内容 |
|---|---|
| 版 | 1。項目の追加は互換、名前と意味の変更は互換でない |
| 認証と認可 | `同じ端末` |
| 使う相手 | `browser` (画面 `/ui/settings/notices`) |
| `waitMs` | 1000 |

## push.key.read

| 項目 | 内容 |
|---|---|
| 目的 | 端末が登録するときに使う、サーバの公開鍵を読む |
| 口 | `GET /api/push/vapid-public-key` |
| 副作用 | なし |

要求の項目は無い。

成功は `200 { publicKey }`。公開鍵は base64url の文字列。

| 入力・状況 | 期待結果 |
|---|---|
| 初めて起動した後 | 鍵を作って保存し、その公開鍵を返す。次からは同じ値 |

## push.subscription.save

| 項目 | 内容 |
|---|---|
| 目的 | 端末を通知の送り先に登録する |
| 口 | `POST /api/push/subscribe` |
| 副作用 | `push_subscriptions` の行を足すか、同じ `endpoint` の行を書き換える |

| 項目 | 型 | 必須 | 値域 |
|---|---|---|---|
| `endpoint` | 文字列 | 必須 | 空でない。https でない値は、登録はできるが送るときに失敗する |
| `keys.p256dh`、`keys.auth` | base64 の文字列 | 必須 | 空でない。長さは送るときに確かめる |
| `label` | 文字列 | 任意 | 端末の呼び名 |
| `userAgent` | 文字列 | 任意 | 省くと要求の `User-Agent` |

成功は `200 { id, ok: true }`。同じ `endpoint` を出し直しても行は増えず、無効にした印も消える。

| `code` (今は HTTP の番号と `error`) | `retryable` | 条件 | 復旧 |
|---|---|---|---|
| 400 `subscription with keys.p256dh and keys.auth required` | 0 | `endpoint` か鍵が文字列でない | ブラウザの登録をやり直す |
| 500 `Internal Server Error` | 0 | `endpoint` か鍵が空の文字列 | 400 で断るように直す |

| 入力・状況 | 期待結果 |
|---|---|
| 同じ端末で 2 回登録する | 同じ `id` |

## push.subscription.list

| 項目 | 内容 |
|---|---|
| 目的 | 登録した端末を一覧する |
| 口 | `GET /api/push/subscriptions` |
| 副作用 | なし |

要求の項目は無い。

成功は `200 { items: { id, endpoint, label, user_agent, created_at, revoked_at }[] }`。生きているものが先、その中で新しい順。鍵は返さない。

| 入力・状況 | 期待結果 |
|---|---|
| 端末が無い | `{ items: [] }` |

## push.subscription.delete

| 項目 | 内容 |
|---|---|
| 目的 | 端末の登録を消す |
| 口 | `DELETE /api/push/subscriptions/{id}` |
| 副作用 | 行を消す |

要求の項目は無い。

成功は `200 { ok: true }`。

| `code` (今は HTTP の番号と `error`) | `retryable` | 条件 | 復旧 |
|---|---|---|---|
| 400 `invalid id` | 0 | 番号が数でない | 番号を直す |
| 404 `not found` | 0 | その番号が無い | 一覧を読み直す |

| 入力・状況 | 期待結果 |
|---|---|
| 2 回目 | 404 |

## push.test

| 項目 | 内容 |
|---|---|
| 目的 | 登録した端末に試しの通知を送る |
| 口 | `POST /api/push/test` |
| 答え方 | [チェーン](chain.md) |
| 副作用 | 端末に通知を出す。先が 404 か 410 を返した登録は無効にする |
| `timeoutMs` | 90000。端末 64 台を 8 台ずつ、1 台 8 秒の 8 回分に余裕を足した |
| `retainMs` | 3600000 |
| `durable` | `true`。送った端末の記録を残し、途中で止まったものは `interrupted` にする。送り直さない |
| `cancel` | `cooperative`。まだ送っていない端末だけを止める |
| 同時に進める数 | 1。超えたら `CHAIN_BUSY` |

### 要求

| 項目 | 型 | 必須 | 値域 |
|---|---|---|---|
| `title` | 文字列 | 任意 | 既定「Memoria テスト通知」 |
| `body` | 文字列 | 任意 | 既定「通知が届けば設定 OK です。」 |
| `url` | 文字列 | 任意 | 既定 `/` |

### チェーンの形

```text
push-test
└─ send × 端末の数 (並列 8)   一つの端末へ送る
```

| 単位 | `after` | 必須 | 結果 | 失敗の理由 | 実行する所 | 目安の時間 |
|---|---|---|---|---|---|---|
| `send`。`key` は端末の `id` | - | 任意 | - | [`notification.send`](notifications.md#チェーンの形) と同じ | 自分から、端末のブラウザの通知サービス | 0.3 秒、上限 8 秒 |

- 深さは 2。端末が 255 を超えたら、超えた分は単位に出ない (送りはする)。
- 端末は並列に 8 台ずつ送る。一つ失敗しても、ほかの端末は止めない。
- 全部の端末で失敗しても根は `succeeded` にする。届いた数は `sent` で分かる。

### 応答とエラー

成功の `data` は `sent:整数, revoked:整数, errors:{ id, status, message }[]`。

| `code` (今は HTTP の番号と `error`) | `retryable` | 条件 | 復旧 |
|---|---|---|---|
| `CHAIN_BUSY` | 1 | 前の試しがまだ終わっていない | 終わるのを待つ |

### 状態と受け入れケース

固有の状態は無い。受付、読み直し、取消、期限は「ステートフルプロセスチェーン」の「状態と操作」に従う。

| 入力・状況 | 期待結果 |
|---|---|
| 端末が 1 台で、すぐ届く | `succeeded`。`sent` は 1 |
| 1 台が答えない | 1 秒で `pending`。届いた端末の結果が入っている。8 秒でその端末が `failed` |
| 登録が切れている端末 | その端末は `revoked` に数え、次からは送らない |

### 切り替え

| 項目 | 内容 |
|---|---|
| 今の口 | `200 { sent, revoked, errors:{ id, status, message }[] }`。端末 8 台ずつ並べて送り、全部終わってから答える。1 台 8 秒まで待つ |
| 今の相手 | `/ui/settings/notices` |
| 変わること | 届いた端末から順に結果が見える |
| 並べて動かす間 | 呼ぶ側がすべて新しい口へ移るまで、今の口を残す。消す前に、このサービスの持ち主に確かめる |
