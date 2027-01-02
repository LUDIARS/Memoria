# AI の使い方 (`settings-ai`)

<!-- node ui/tools/build.mjs が作る。手で直さない -->

開く所: `#settings-ai`

必須パーツ:

- `setting-auto`: AI に勝手にさせる事と、させない事を決めます。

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

### `setting-ai.get`

AI の使い方の設定と、この Memoria の様子。段は `read`。使うパーツ: `setting-machine`、`setting-programs`

今の口: `GET /api/llm/config`

渡す物は無い。

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `config.bins.claude` | 文字 | 必ず |
| `config.bins.codex` | 文字 | 必ず |
| `config.bins.gemini` | 文字 | 必ず |
| `config.git_bash_path` | 文字 | 必ず |
| `runtime.data_dir` | 文字 | 必ず |
| `runtime.platform` | 文字 | 必ず |
| `runtime.port` | 整数 | 必ず |

断り:

- `admin authorization required`: Memoria を動かしている PC から開いた時だけ使えます。

config には、伏せた鍵の欄と、ローカル LLM の欄もある。画面では使わない。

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

### `setting-ai.save-programs`

AI のコマンドの場所を保存する。段は `write`。行う前に確かめる。使うパーツ: `setting-programs`

今の口: `PATCH /api/llm/config`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `claude` | 文字 | 必須 | 入力欄「Claude CLI」 |
| `gemini` | 文字 | 必須 | 入力欄「Gemini CLI」 |
| `codex` | 文字 | 必須 | 入力欄「Codex CLI」 |
| `git_bash_path` | 文字 | 任意 | 入力欄「git-bash (Windows だけ)」 |

答えの中身は使わない。行えたかどうかだけを見る。

断り:

- `admin authorization required`: Memoria を動かしている PC から開いた時だけ使えます。

画面の口は、平らな入力を受けて、今の口の形に組み直す。今の口は { bins: { claude, gemini, codex }, git_bash_path } を受ける。

## 移る先

`#settings-models`
