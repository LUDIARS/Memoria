# personality — 人格の指標の共有

タスク、日記、行動の記録から出した指標だけを、鍵を持つ相手 (Volputas) に渡す。元の文は渡さない。正本は `native/server/src/personality/`。

## 共通

全部の口に当てはまる決まり (来てよい相手、本文の上限、`error` の形、停止中の答え) は [common.md](common.md) にある。
この文書の API に共通する項目は次のとおり。各節には、ここと違う所だけを書く。

| 項目 | 内容 |
|---|---|
| 版 | 1。項目の追加は互換、名前と意味の変更は互換でない |
| 認証と認可 | `同じ端末` |
| 使う相手 | `browser` (画面 `/ui/settings` の共有) |
| `waitMs` | 1000 |

## personality.status.read

| 項目 | 内容 |
|---|---|
| 目的 | 共有しているか、鍵があるかを読む |
| 口 | `GET /api/personality-export/status` |
| 副作用 | なし |

要求の項目は無い。

成功は `200 { enabled, hasToken, issuedAt, expiresAt }`。時刻は ISO 8601 の UTC か null。鍵の値は返さない。

| 入力・状況 | 期待結果 |
|---|---|
| 何もしていない | `{ enabled: false, hasToken: false, issuedAt: null, expiresAt: null }` |

## personality.settings.edit

| 項目 | 内容 |
|---|---|
| 目的 | 共有を始める、止める |
| 口 | `PATCH /api/personality-export/settings` |
| 副作用 | 設定 `external_share_voluptas_personality_enabled` を変える。止めても鍵は残る |

| 項目 | 型 | 必須 | 値域 |
|---|---|---|---|
| `enabled` | 真偽 | 必須 |  |

成功は `200` で、`personality.status.read` と同じ形。

| `code` (今は HTTP の番号と `error`) | `retryable` | 条件 | 復旧 |
|---|---|---|---|
| 400 `invalid JSON body`、`enabled must be a boolean` | 0 | 本文か型が違う | 要求を直す |

| 入力・状況 | 期待結果 |
|---|---|
| `{ enabled: true }` | `enabled` が true になる |

## personality.token.issue

| 項目 | 内容 |
|---|---|
| 目的 | 相手に渡す鍵を作る |
| 口 | `POST /api/personality-export/token` |
| 副作用 | 前の鍵を無効にし、新しい鍵のハッシュだけを残す |

要求の項目は無い。

成功は `200 { token, issuedAt, expiresAt }`。鍵の値を返すのはこの応答だけで、30 日で切れる。

| `code` (今は HTTP の番号と `error`) | `retryable` | 条件 | 復旧 |
|---|---|---|---|
| 400 `external_share_voluptas_personality is disabled` | 0 | 共有を始めていない | 先に共有を始める |

| 入力・状況 | 期待結果 |
|---|---|
| もう一度作る | 前の鍵は使えなくなる |

## personality.token.revoke

| 項目 | 内容 |
|---|---|
| 目的 | 鍵を無効にする |
| 口 | `DELETE /api/personality-export/token` |
| 副作用 | 残したハッシュと時刻を消す |

要求の項目は無い。

成功は `200 { ok: true }`。鍵が無くても同じ。

| 入力・状況 | 期待結果 |
|---|---|
| 無効にした後に相手が読む | 404 |

## personality.features.read

| 項目 | 内容 |
|---|---|
| 目的 | 相手のサービスが、直近 90 日の指標を読む |
| 口 | `GET /api/external/personality-features` |
| 認証と認可 | `同じ端末` のうえで、`Authorization: Bearer <鍵>`。別の端末の Volputas からは、鍵を見る前に 403 になる |
| 副作用 | なし |
| 使う相手 | `volputas` (`player-profile-server` の `memoriaService.js`) |
| `waitMs` | 5000。タスクの置き場所が Actio のとき、Actio の一覧を待つ。相手の待ちは 10 秒なので、それより短くする。今は Actio を最大 15 秒待つので、相手が先に切れる |

要求の項目は無い。

成功は `200` で、次の項目を返す。

| 項目 | 型 | 内容 |
|---|---|---|
| `axes` | オブジェクト | 指標の名前と値 |
| `sampleWindowDays` | 整数 | 90 |
| `computedAt` | ISO 8601 の UTC | 計算した時刻 |
| `counts` | `{ tasks, diaries, activities }` | 使った件数。行動は新しい 2000 件まで |

| `code` (今は HTTP の番号と `error`) | `retryable` | 条件 | 復旧 |
|---|---|---|---|
| 404 `not found` | 0 | 共有していない、鍵が無い、違う、切れた。口があることも教えないため、分けずに 404 にする | Memoria の画面で鍵を作り直す |
| 403 `same-machine access required` | 0 | 別の端末から呼んだ | 同じ端末から呼ぶ。別の端末から使うなら、鍵で通す口を作る |
| 500 `Internal Server Error` | 1 | Actio が答えない | 時間を置く |

| 入力・状況 | 期待結果 |
|---|---|
| 正しい鍵 | `axes` と件数。題名や日記の文は入らない |
| 31 日前に作った鍵 | 404 |
