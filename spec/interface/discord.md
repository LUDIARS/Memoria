# discord — Discord の Bot の API

Bot の設定を読み書きし、投稿を頼む。仕組みは [feature/discord-bot.md](../feature/discord-bot.md) にある。

## 共通

全部の口に掛かる決まりは [common.md](common.md) にある。この文書の口には、特に書かなければ次が当てはまる。

| 項目 | 内容 |
|---|---|
| 版 | [common.md](common.md#運び方と版) |
| 認証と認可 | [`同じ端末`](common.md#来てよい相手) |
| 使う相手 | `browser` |
| `waitMs` | 1000 |
| 同時に進める数 | サービス全体の糸 (16 本) に従う |

## discord.config.read

`GET /api/discord/config`。単発、副作用なし。

| 応答 | 型 | 内容 |
|---|---|---|
| `config` | オブジェクト | [設定の形](#設定の形) |
| `token_set` | 真偽 | Bot の鍵があるか。鍵そのものは返さない |
| `ready` | 真偽 | 起動に要る設定が揃っているか。つながっているかどうかではない |
| `reason` | 文字列 | 揃っていない理由。`disabled`、`Bot token 未設定`、`self_user_id 未設定`、`guild_id 未設定`。揃っていれば空 |

## discord.config.update

`PATCH /api/discord/config`。単発、副作用あり。書いた項目だけを替える。

要求は [設定の形](#設定の形) の「書ける」項目と、次の 1 つ。

| 要求 | 型 | 必須 | 値域 |
|---|---|---|---|
| `botToken` | 文字列 | 任意 | 空なら今のまま。この口で消すことはできない |

応答は `ok: true`、`config`、`token_set`。

- 真偽の項目は、JavaScript の真偽の決まりで読む。文字の `"false"` は `true` になる。
- `enabled`、`botToken`、`guildId` は、本体を起動し直すと効く。投稿と自動の登録の入り切りは、次の投稿や発言から効く。

| 入力・状況 | 期待結果 |
|---|---|
| `{"announce":false}` | `announce` だけが変わる |
| `{}` | 何も変えず、今の設定を返す |

### 設定の形

| 項目 | 型 | 書ける | 内容 |
|---|---|---|---|
| `enabled` | 真偽 | 書ける | Bot を動かすか。既定 `false` |
| `selfUserId`、`guildId` | 文字列 | 書ける | 自分とサーバーの番号。形は確かめない |
| `captureMessage`、`capturePresence`、`captureVoice`、`captureReaction` | 真偽 | 書ける | 記録するもの |
| `aiProcess`、`mentionNotify`、`announce` | 真偽 | 書ける | AI での見分け、自分へのメンション、`#announce` への投稿 |
| `autoTask`、`autoMemo`、`autoBookmark`、`autoMeal`、`autoRecommend` | 真偽 | 書ける | 発言からの自動の登録 |
| `monitor`、`news`、`briefing` | 真偽 | 読むだけ | 状態のカード、ニュース、定期の知らせ |
| `newsTime`、`recommendTime` | 文字列 | 書くだけ | 毎日の投稿の時刻 (`H:MM`)。応答には入らない。読めない形なら既定の時刻になる |

`enabled` のほかの真偽は、既定が `true`。

## discord.message.announce

文を `#announce` に投稿する。

| 項目 | 内容 |
|---|---|
| 目的 | 知らせの投稿を、人や道具が頼む |
| 口 | `POST /api/discord/announce`。チェーン |
| 使う相手 | リポの中に、呼ぶ側は無い。本体の中の知らせは、口を通らない |
| 副作用 | Discord に 1 件投稿する。設定があれば、自分をメンションする |
| `timeoutMs` | 125000。Discord の 120 秒に、受付の分を足した |
| `durable` | `true` |
| 同時に進める数 | 2 つまで。超えたら `CHAIN_BUSY` |

| 要求 | 型 | 必須 | 値域 |
|---|---|---|---|
| `text` | 文字列 | 必須 | 空白だけは不可。1900 字を超えた分は切る |

```text
discord-announce
└─ message        #announce へ送る
```

| 単位 | `after` | 必須 | 結果 | 失敗の理由 | 実行する所 | 目安の時間 |
|---|---|---|---|---|---|---|
| `message` | - | 必須 | `messageId:文字列` | `not-ready` (再試行可、`none`)、`turned-off` (再試行不可、`none`)、`discord-unavailable` (再試行可、`unknown`) | Discord の API | 1 秒、上限 120 秒 |

深さは 2、単位は 2。成功の `data` は `messageId`。

| `code` | `retryable` | 条件 | 復旧 |
|---|---|---|---|
| `MEMORIA_INVALID_ARGUMENT` | 0 | `text` が無い | 要求を直す |
| `CHAIN_BUSY` | 1 | 2 つを超えた | 時間を置いて出し直す |

| 入力・状況 | 期待結果 |
|---|---|
| Discord が 1 秒以内に答える | `succeeded` の応答一つ |
| 送りすぎの制限に当たる | 1 秒で `pending`。送れると push で終端が届く |
| Bot がつながっていない | `message` は `not-ready` で `failed`、根は `failed` |

| 切り替え | 内容 |
|---|---|
| 今の口 | 同じ path。終わるまで答えない。投稿できれば `200 {"ok":true}`。できなければ `409` で `ok: false`、`error`、`reason` (同じ文)。`text` が無ければ `400 text required` |
| 今の時間 | 送りすぎの制限に当たると、1 回の待ちが最長 15 分になる。全体の上限は無い |
| 変わること | 投稿できなかったことと、その理由が届く |
| 並べて動かす間 | 呼ぶ側が無いので、残さない |

## discord.recommendation.post

おすすめを新しく作り、`#recommend` に投稿する。

| 項目 | 内容 |
|---|---|
| 目的 | 毎朝の投稿を待たずに、いま作って確かめる |
| 口 | `POST /api/discord/recommend/post-now`。チェーン |
| 使う相手 | リポの中に、呼ぶ側は無い |
| 副作用 | おすすめの回を一つ作り、Discord に 6 件まで投稿する。LLM を 9 回まで呼ぶ |
| `timeoutMs` | 6200000。分析 3000 秒、まとめ 3000 秒、投稿 120 秒に、保存の分を足した |
| `durable` | `true` |
| 同時に進める数 | 1 つ。画面からのおすすめ作りと合わせて数える。二つ目は[相乗り](common.md#相乗り)する |

要求の本文は読まない。

### おすすめのチェーンの形

```text
discord-recommend
├─ recommend                            おすすめを作る。中の段は、画面からのおすすめ作りと同じ
│  ├─ analyses
│  │  └─ analyst × 材料の種類 (8)       材料ごとの分析 (LLM)。並列
│  └─ synthesis    after analyses       まとめて選ぶ (LLM)
└─ posts           after recommend      #recommend へ順に投稿する
```

| 単位 | `after` | 必須 | 結果 | 失敗の理由 | 実行する所 | 目安の時間 |
|---|---|---|---|---|---|---|
| `recommend` | - | 必須 | `items:整数` | `child-failed`、`superseded` (ほかの頼みで取り消された。再試行可) | 自分 | 子による |
| `analyses` | - | 必須 | なし。子をまとめるだけ | なし。子が全部失敗しても `succeeded` | 自分 | 子による |
| `analyst` (`key` は材料の種類) | - | 任意 | `input_summary:文字列, characters:整数` | `llm-failed` (再試行可、`none`) | LLM (`recommendation_agent`) | 上限 3000 秒 |
| `synthesis` | `analyses` | 必須 | `items:整数` | `llm-failed` (再試行可、`none`) | LLM (`recommendation_synthesize`) | 上限 3000 秒 |
| `posts` | `recommend` | 必須 | `posted:整数, failed:整数` | `discord-unavailable` (再試行可、`unknown`)。1 つも投稿できないとき | Discord の API | 数秒、上限 120 秒 |

深さは 4、単位は最大 13。`synthesis` の結果はその時点で保存され、投稿に失敗しても残る。

成功の `data` は `items` (選んだ数) と `posted`。

| `code` | `retryable` | 条件 | 復旧 |
|---|---|---|---|
| `MEMORIA_NOT_CONFIGURED` | 0 | LLM の設定がおすすめに使えない、Bot がつながっていない | 設定を直す |

| 入力・状況 | 期待結果 |
|---|---|
| 材料が少なく、LLM と Discord が 1 秒以内に終わる | `succeeded` の応答一つ |
| ふだん | 1 秒で `pending`。`analyst` が一つずつ終わり、`posts` の後に push で終端が届く |
| `analyst` の一つが失敗 | その単位は `failed`、根は `succeeded`。残りの分析でまとめる |
| `synthesis` が失敗 | `posts` は `skipped`、根は `failed` |

| 切り替え | 内容 |
|---|---|
| 今の口 | 同じ path。終わるまで答えない。`200` で `ok: true` と `count` (投稿できた数)。だめなら `409` で `ok: false`、`error`、`reason` (同じ文) |
| 今の時間 | 要求の糸を 1 本、最長 6000 秒と投稿の間ふさぐ |
| 変わること | 段ごとの具合と、投稿できた数が届く。今は、作っている途中の回を取り消して始める |
| 並べて動かす間 | 呼ぶ側が無いので、残さない |

## C++ の版に無い口

タスクの知らせは Actio が持つので、移さないと決めた (`spec/plan/cpp-port.md` の 7 章)。

| 口 | 置き換え先 |
|---|---|
| `GET /api/discord/notify-triggers` | 無い |
| `PUT /api/discord/notify-triggers` | 無い |
| `POST /api/discord/notify-triggers/{id}/test` | 無い |
