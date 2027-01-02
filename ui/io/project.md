# リポジトリ (`project`)

<!-- node ui/tools/build.mjs が作る。手で直さない -->

リポジトリ 1 つの PR、Issue、コミットです。

開く所: `#project`

受け取る値 (`#project?名前=値`): `id`

必須パーツ:

- `project-view`: いまの様子と、確認の結果を見るためです。
- `project-items`: 残っている PR と Issue を見るためです。

## 読む

### `projects.list`

見ているリポジトリ。段は `read`。使うパーツ: `project-view`

今の口: `GET /api/repos`

渡す物は無い。

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `items[].ci_conclusion` | 文字 (空あり) | 無い時がある |
| `items[].ci_run_at` | 文字 (空あり) | 無い時がある |
| `items[].ci_status` | 文字 (空あり) | 無い時がある |
| `items[].ci_url` | 文字 (空あり) | 無い時がある |
| `items[].ci_workflow_name` | 文字 (空あり) | 無い時がある |
| `items[].default_branch` | 文字 (空あり) | 無い時がある |
| `items[].fetch_error` | 文字 (空あり) | 無い時がある |
| `items[].fetched_at` | 文字 (空あり) | 無い時がある |
| `items[].html_url` | 文字 | 必ず |
| `items[].id` | 整数 | 必ず |
| `items[].last_commit_at` | 文字 (空あり) | 無い時がある |
| `items[].last_commit_message` | 文字 (空あり) | 無い時がある |
| `items[].last_commit_url` | 文字 (空あり) | 無い時がある |
| `items[].name` | 文字 | 必ず |
| `items[].open_issue_count` | 整数 (空あり) | 無い時がある |
| `items[].open_pr_count` | 整数 (空あり) | 無い時がある |
| `items[].owner` | 文字 | 必ず |

1 件も無い時: 「このリポジトリは、もう一覧にありません。」

前に GitHub から取った控えを返す。GitHub から来た時刻は ISO 8601、fetched_at は UTC の「YYYY-MM-DD HH:MM:SS」なので、画面の口が ISO 8601 に直して渡す。

### `project-items.list`

開いている PR と Issue。段は `read`。使うパーツ: `project-items`

今の口: `GET /api/repos/{id}/items`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `id` | 整数 | 必須 | `{$props.id\|num}` |
| `limit` | 整数 | 任意 | `50` |

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `items[].author` | 文字 (空あり) | 無い時がある |
| `items[].html_url` | 文字 | 必ず |
| `items[].id` | 整数 | 必ず |
| `items[].kind` | `pr` `issue` | 必ず |
| `items[].number` | 整数 | 必ず |
| `items[].title` | 文字 | 必ず |
| `items[].updated_at` | ISO 8601 の時刻 (空あり) | 無い時がある |

1 件も無い時: 「開いている PR と Issue はありません。」

断り:

- `invalid id`: 番号が正しくありません。一覧から開き直してください。
- `not_found`: このリポジトリは、もう一覧にありません。

新しい 50 件まで。

### `project-commits.list`

直近のコミット。段は `read`。使うパーツ: `project-commits`

今の口: `GET /api/repos/{id}/commits`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `id` | 整数 | 必須 | `{$props.id\|num}` |
| `limit` | 整数 | 任意 | `10` |

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `error` | 文字 (空あり) | 無い時がある |
| `items[].author` | 文字 (空あり) | 無い時がある |
| `items[].html_url` | 文字 | 必ず |
| `items[].message` | 文字 | 必ず |
| `items[].sha` | 文字 | 必ず |
| `items[].when` | ISO 8601 の時刻 (空あり) | 無い時がある |

1 件も無い時: 「直近のコミットはありません。」

断り:

- `invalid id`: 番号が正しくありません。一覧から開き直してください。
- `not_found`: このリポジトリは、もう一覧にありません。
- `時間の掛かる処理が重なっています。少し待ってから、もう一度試してください`: 時間の掛かる処理が重なっています。少し待ってから、もう一度試してください。

その場で GitHub を読む。GitHub が断った時は、error に理由が入る。

## 行う

### `projects.refresh`

リポジトリ 1 つを GitHub から読み直す。段は `write`。使うパーツ: `project-view`

今の口: `POST /api/repos/{id}/refresh`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `id` | 整数 | 必須 | `{id}` |

答えの中身は使わない。行えたかどうかだけを見る。

断り:

- `invalid id`: 番号が正しくありません。一覧から開き直してください。
- `not_found`: このリポジトリは、もう一覧にありません。
- `時間の掛かる処理が重なっています。少し待ってから、もう一度試してください`: 時間の掛かる処理が重なっています。少し待ってから、もう一度試してください。

### `projects.remove`

リポジトリを一覧から外す。GitHub の物は変わらない。段は `human`。行う前に確かめる。使うパーツ: `project-view`

今の口: `DELETE /api/repos/{id}`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `id` | 整数 | 必須 | `{id}` |

答えの中身は使わない。行えたかどうかだけを見る。

断り:

- `invalid id`: 番号が正しくありません。一覧から開き直してください。

## 移る先

`#projects`
