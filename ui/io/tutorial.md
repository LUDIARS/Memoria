# はじめての Memoria (`tutorial`)

<!-- node ui/tools/build.mjs が作る。手で直さない -->

はじめに決めておく事と、できる事を、6 枚で案内します。

開く所: `#tutorial`

受け取る値 (`#tutorial?名前=値`): `step` (初めは 1)

必須パーツ:

- `tutorial-steps`: はじめに決める事を、順番に済ませます。

## 読む

### `setting-flags.get`

機能の入切と、表示の設定。段は `read`。使うパーツ: `setting-auto`

今の口: `GET /api/privacy/settings`

渡す物は無い。

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `settings.activity_app_sampling_enabled` | 真偽 | 必ず |
| `settings.activity_steam_enabled` | 真偽 | 必ず |
| `settings.bookmarks_auto_summarize` | 真偽 | 必ず |
| `settings.diary_auto_generate` | 真偽 | 必ず |
| `settings.domain_catalog_auto_classify` | 真偽 | 必ず |
| `settings.meals_auto_vision` | 真偽 | 必ず |
| `settings.page_metadata_auto_fetch` | 真偽 | 必ず |

### `tutorial.extension`

Chrome 拡張から届いているか。段は `read`。使うパーツ: `tutorial-extension`

今の口: `GET /api/extension/status`

渡す物は無い。

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `active` | 真偽 | 必ず |
| `last_seen` | ISO 8601 の時刻 (空あり) | 無い時がある |

5 分以内に届いていれば active。

### `tutorial.server`

この Memoria の番地。段は `read`。使うパーツ: `tutorial-extension`

今の口: `GET /api/server/info`

渡す物は無い。

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `extension_url` | 文字 | 必ず |

### `track-key.show`

位置を受ける口の鍵があるか。段は `read`。使うパーツ: `tutorial-location`

今の口: `GET /api/locations/settings`

渡す物は無い。

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `has_key` | 真偽 | 必ず |

口は鍵の頭と終わりも返すが、画面の口は渡さない。

### `setting-maps.get`

地図の鍵があるか。段は `read`。使うパーツ: `setting-maps`

今の口: `GET /api/maps/config`

渡す物は無い。

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `hasKey` | 真偽 | 必ず |

今の口は、鍵の値 (apiKey) も返す。画面の口は、hasKey だけを返す。

## 行う

### `setting-flags.save`

機能の入切と、表示の設定を保存する。段は `write`。使うパーツ: `setting-auto`

今の口: `PATCH /api/privacy/settings`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `bookmarks_auto_summarize` | 真偽 | 任意 | 入力欄「ブックマークを保存したら、要約と分類を作る」 |
| `page_metadata_auto_fetch` | 真偽 | 任意 | 入力欄「開いたページの種類と短い要約を取る」 |
| `domain_catalog_auto_classify` | 真偽 | 任意 | 入力欄「サイトの名前と分類を調べる」 |
| `meals_auto_vision` | 真偽 | 任意 | 入力欄「食事の写真や名前から、カロリーと栄養を推定する」 |
| `diary_auto_generate` | 真偽 | 任意 | 入力欄「毎日 0 時に日記、日曜の 23 時に週報を作る」 |
| `activity_app_sampling_enabled` | 真偽 | 任意 | 入力欄「この PC で、いちばん前のアプリの名前を 30 秒おきに残す」 |
| `activity_steam_enabled` | 真偽 | 任意 | 入力欄「最近遊んだ Steam のゲームを 1 時間おきに取る」 |

答えの中身は使わない。行えたかどうかだけを見る。

書いた欄だけを直す。形の違う値は断らずに無視し、数は決まった範囲に丸める。

### `setting-maps.find-key`

この PC の gcloud から、地図の鍵を探して保存する。段は `human`。行う前に確かめる。使うパーツ: `setting-maps`

今の口: `POST /api/maps/config/auto-fetch`

渡す物は無い。

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `error` | 文字 | 無い時がある |
| `ok` | 真偽 | 必ず |
| `picked` | 形の決まらない値 | 無い時がある |
| `project` | 文字 | 無い時がある |
| `reason` | `not_installed` `not_authenticated` `no_project` `no_keys` `no_string` `exec_failed` | 無い時がある |

見つからなくても 200 で、ok が false になる。今の口は、見つけた鍵の値も返す。画面の口は、鍵の値を落とす。

### `tutorial.finish`

案内を見終えた印を付ける。段は `write`。使うパーツ: `tutorial-finish`

今の口: `POST /api/tutorial/complete`

渡す物は無い。

答えの中身は使わない。行えたかどうかだけを見る。

## 移る先

`#bookmarks`、`#diary`、`#dictionary`、`#digs`、`#domains`、`#hub-news`、`#hub-worklog`、`#meals`、`#notes`、`#recommend`、`#settings-notices`、`#tasks`、`#track-settings`、`#tracks`、`#trends`、`#tutorial`、`#workplaces`、`/ui/settings/api`、`/ui/tutorial?step=5`
