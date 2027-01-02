# 見張るサイトを直す (`release-source`)

<!-- node ui/tools/build.mjs が作る。手で直さない -->

サイト 1 つの、見に行き方です。

開く所: `#release-source`

受け取る値 (`#release-source?名前=値`): `id`

必須パーツ:

- `release-source-edit`: うまく取れないサイトの見に行き方を直します。

## 読む

### `release.config`

巡回の設定と、見張るサイト。段は `read`。使うパーツ: `release-source-edit`

今の口: `GET /api/release-watch/config`

渡す物は無い。

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `sources[].enabled` | 真偽 | 必ず |
| `sources[].id` | 文字 | 必ず |
| `sources[].includePattern` | 文字 (空あり) | 必ず |
| `sources[].kind` | `github_releases` `github_tags` `rss` `html` | 必ず |
| `sources[].name` | 文字 | 必ず |
| `sources[].notesUrlTemplate` | 文字 (空あり) | 必ず |
| `sources[].url` | 文字 | 必ず |

1 件も無い時: 「このサイトは、もう見張っていません。」

断り:

- `same-machine access required`: Memoria を動かしている PC から開いた時だけ使えます。

## 行う

### `release.source-save`

見張るサイト 1 つの設定を直す。段は `write`。使うパーツ: `release-source-edit`

**Memoria (C++) に、まだ口が無い。** 今の口は、設定の全部を 1 回で書き換える `PUT /api/release-watch/config` だけ。サーバの画面が、読んで、1 か所だけ直して、全部を書き戻している (`native/server/src/ui/source_settings/source_settings.cpp`)。宣言の画面は並びを組み立てられず、ほかの人の直しも消える。 想定する口: `PUT /api/release-watch/sources/{id}`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `name` | 文字、80 文字まで | 必須 | 入力欄「名前」 |
| `kind` | `github_releases` `github_tags` `rss` `html` | 必須 | 入力欄「種類」 |
| `url` | 文字、2000 文字まで | 必須 | 入力欄「URL」 |
| `notesUrlTemplate` | 文字 (空あり) | 任意 | 入力欄「リリースノートの URL」 |
| `includePattern` | 文字 (空あり) | 任意 | 入力欄「見る版の絞り込み」 |
| `enabled` | 真偽 | 必須 | 入力欄「巡回する」 |
| `id` | 文字、80 文字まで | 必須 | `{id}` |

答えの中身は使わない。行えたかどうかだけを見る。

断り:

- `unknown source`: このサイトは、もう見張っていません。
- `invalid release-watch config`: 入れた値に正しくない所があります。時刻は 0 から 23、版の数は 1 から 10、URL は http:// か https:// で始まる形にしてください。
- `same-machine access required`: Memoria を動かしている PC から開いた時だけ使えます。

### `release.source-remove`

見張るサイトから外す。段は `human`。行う前に確かめる。使うパーツ: `release-source-edit`

**Memoria (C++) に、まだ口が無い。** 今の口は、設定の全部を 1 回で書き換える `PUT /api/release-watch/config` だけ。サーバの画面が、読んで、1 か所だけ直して、全部を書き戻している (`native/server/src/ui/source_settings/source_settings.cpp`)。宣言の画面は並びを組み立てられず、ほかの人の直しも消える。 想定する口: `DELETE /api/release-watch/sources/{id}`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `id` | 文字、80 文字まで | 必須 | `{id}` |

答えの中身は使わない。行えたかどうかだけを見る。

断り:

- `unknown source`: このサイトは、もう見張っていません。
- `same-machine access required`: Memoria を動かしている PC から開いた時だけ使えます。

## 移る先

`#release-settings`
