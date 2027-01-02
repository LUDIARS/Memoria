# ソフトの新しい版 (`releases`)

<!-- node ui/tools/build.mjs が作る。手で直さない -->

使っている道具の公式の更新履歴を毎日見に行き、新しい版を日本語でまとめます。

開く所: `#releases`

必須パーツ:

- `release-digest`: 使っている道具の変わった所を、まとめて知ります。

## 読む

### `release.digest`

見張っているサイトの新しい版のまとめ。段は `read`。使うパーツ: `release-digest`

今の口: `GET /api/release-watch/digest`

渡す物は無い。

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `busy` | 真偽 | 必ず |
| `digest.date` | 文字 (空あり) | 無い時がある |
| `digest.generatedAt` | ISO 8601 の時刻 | 無い時がある |
| `digest.sources` | 並び | 無い時がある |
| `digest.sources[].entries[].publishedAt` | 文字 (空あり) | 無い時がある |
| `digest.sources[].entries[].summaryJa` | 文字 | 無い時がある |
| `digest.sources[].entries[].url` | 文字 | 無い時がある |
| `digest.sources[].entries[].version` | 文字 | 無い時がある |
| `digest.sources[].error` | 文字 (空あり) | 無い時がある |
| `digest.sources[].fetchedAt` | ISO 8601 の時刻 | 無い時がある |
| `digest.sources[].sourceId` | 文字 | 無い時がある |
| `digest.sources[].sourceKind` | `github_releases` `github_tags` `rss` `html` | 無い時がある |
| `digest.sources[].sourceName` | 文字 | 無い時がある |
| `digest.sources[].url` | 文字 | 無い時がある |

1 件も無い時: 「見張っているサイトはありません。」、「まだ取っていません。」

断り:

- `same-machine access required`: Memoria を動かしている PC から開いた時だけ使えます。

date は、全部のサイトを巡回し終えた日。1 つのサイトだけの更新では変わらない。

## 行う

### `release.refresh`

見張っているサイトを今すぐ巡回する。段は `write`。使うパーツ: `release-digest`

今の口: `POST /api/release-watch/refresh`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `source` | 文字、80 文字まで | 任意 | `{sourceId}` |

答えの中身は使わない。行えたかどうかだけを見る。

断り:

- `unknown source`: このサイトは、もう見張っていません。
- `release crawl already running`: いま、新しい版を見に行っています。終わるまで待ってください。
- `時間の掛かる処理が重なっています。少し待ってから、もう一度試してください`: 時間の掛かる処理が重なっています。少し待ってから、もう一度試してください。
- `stopping`: Memoria を終わらせている所です。動き出してから、もう一度試してください。
- `same-machine access required`: Memoria を動かしている PC から開いた時だけ使えます。

source は ?source= で渡す。省くと全部。巡回し終えてから返る。

## 移る先

`#hub-ai`、`#release-settings`
