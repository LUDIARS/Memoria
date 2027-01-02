# 世の中のトレンド (`trend-topics`)

<!-- node ui/tools/build.mjs が作る。手で直さない -->

トレンドは Tendentia が集めています。ここでは、ジャンルごとの注目だけを出します。

開く所: `#trend-topics`

必須パーツ:

- `trend-topic-summary`: いま世の中で何が話題かを、ジャンルごとに知ります。

## 読む

### `trend-topic.summary`

Tendentia が集めたトレンドの、ジャンルごとの注目。段は `read`。使うパーツ: `trend-topic-summary`

今の口: `GET /api/tendentia/summary`

渡す物は無い。

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `available` | 真偽 | 必ず |
| `openUrl` | 文字 (空あり) | 必ず |
| `reason` | 文字 | 無い時がある |
| `summary.crossHits[].sourceNames` | 文字の並び | 無い時がある |
| `summary.crossHits[].title` | 文字 | 無い時がある |
| `summary.genres[].genre` | 文字 | 無い時がある |
| `summary.genres[].highlights[].rank` | 数 | 無い時がある |
| `summary.genres[].highlights[].reasons` | 文字の並び | 無い時がある |
| `summary.genres[].highlights[].sourceName` | 文字 | 無い時がある |
| `summary.genres[].highlights[].title` | 文字 | 無い時がある |
| `summary.genres[].highlights[].url` | 文字 (空あり) | 無い時がある |
| `summary.genres[].label` | 文字 | 無い時がある |
| `summary.lastCrawledAt` | 文字 (空あり) | 無い時がある |

1 件も無い時: 「ありません。」、「いまは、新しく出た物も、急に上がった物もありません。」

断り:

- `時間の掛かる処理が重なっています。少し待ってから、もう一度試してください`: 時間の掛かる処理が重なっています。少し待ってから、もう一度試してください。
- `stopping`: Memoria を終わらせている所です。動き出してから、もう一度試してください。
- `same-machine access required`: Memoria を動かしている PC から開いた時だけ使えます。

Tendentia につながらない時も 200 で、available が偽になり、reason に理由の文が入る。reasons は cross、new、up のほかの語も、そのまま通る。

## 移る先

`#hub-ai`
