# 見張るサイトの設定 (`release-settings`)

<!-- node ui/tools/build.mjs が作る。手で直さない -->

巡回の時刻と、見に行くサイトを決めます。

開く所: `#release-settings`

必須パーツ:

- `release-settings`: いつ巡回し、いくつの版を出すかを決めます。
- `release-source-list`: 何を見張っているかを確かめます。

## 読む

### `release.config`

巡回の設定と、見張るサイト。段は `read`。使うパーツ: `release-settings`、`release-source-list`

今の口: `GET /api/release-watch/config`

渡す物は無い。

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `enabled` | 真偽 | 必ず |
| `refreshHour` | 整数 | 必ず |
| `sources[].enabled` | 真偽 | 必ず |
| `sources[].id` | 文字 | 必ず |
| `sources[].kind` | `github_releases` `github_tags` `rss` `html` | 必ず |
| `sources[].name` | 文字 | 必ず |
| `sources[].url` | 文字 | 必ず |
| `versionsPerSource` | 整数 | 必ず |

1 件も無い時: 「見張るサイトがありません。」

断り:

- `same-machine access required`: Memoria を動かしている PC から開いた時だけ使えます。

## 行う

### `release.config-save`

巡回するかと、時刻と、版の数を保存する。段は `write`。使うパーツ: `release-settings`

**Memoria (C++) に、まだ口が無い。** 今の口は、設定の全部を 1 回で書き換える `PUT /api/release-watch/config` だけ。サーバの画面が、読んで、1 か所だけ直して、全部を書き戻している (`native/server/src/ui/source_settings/source_settings.cpp`)。宣言の画面は並びを組み立てられず、ほかの人の直しも消える。 想定する口: `PATCH /api/release-watch/config`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `enabled` | 真偽 | 必須 | 入力欄「毎日巡回する」 |
| `refreshHour` | 整数 | 必須 | 入力欄「巡回する時刻 (時)」 |
| `versionsPerSource` | 整数 | 必須 | 入力欄「サイトごとに出す版の数」 |

答えの中身は使わない。行えたかどうかだけを見る。

断り:

- `invalid release-watch config`: 入れた値に正しくない所があります。時刻は 0 から 23、版の数は 1 から 10、URL は http:// か https:// で始まる形にしてください。
- `same-machine access required`: Memoria を動かしている PC から開いた時だけ使えます。

時刻は 0 から 23、版の数は 1 から 10。

### `release.source-add`

見張るサイトを足す。段は `write`。使うパーツ: `release-source-add`

**Memoria (C++) に、まだ口が無い。** 今の口は、設定の全部を 1 回で書き換える `PUT /api/release-watch/config` だけ。サーバの画面が、読んで、1 か所だけ直して、全部を書き戻している (`native/server/src/ui/source_settings/source_settings.cpp`)。宣言の画面は並びを組み立てられず、ほかの人の直しも消える。 想定する口: `POST /api/release-watch/sources`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `name` | 文字、80 文字まで | 必須 | 入力欄「名前」 |
| `kind` | `github_releases` `github_tags` `rss` `html` | 必須 | 入力欄「種類」 |
| `url` | 文字、2000 文字まで | 必須 | 入力欄「URL」 |
| `notesUrlTemplate` | 文字 (空あり) | 任意 | 入力欄「リリースノートの URL」 |
| `includePattern` | 文字 (空あり) | 任意 | 入力欄「見る版の絞り込み」 |
| `enabled` | 真偽 | 必須 | 入力欄「巡回する」 |

答えの中身は使わない。行えたかどうかだけを見る。

断り:

- `invalid release-watch config`: 入れた値に正しくない所があります。時刻は 0 から 23、版の数は 1 から 10、URL は http:// か https:// で始まる形にしてください。
- `same-machine access required`: Memoria を動かしている PC から開いた時だけ使えます。

番号はサーバが決める。サイトは 40 件まで。

## 移る先

`#release-source`、`#releases`
