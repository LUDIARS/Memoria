# プロジェクト (`projects`)

<!-- node ui/tools/build.mjs が作る。手で直さない -->

見ているリポジトリの進み具合です。

開く所: `#projects`

必須パーツ:

- `project-list`: どのリポジトリが動いていて、どこが失敗しているかを見るためです。

## 読む

### `projects.list`

見ているリポジトリ。段は `read`。使うパーツ: `project-list`

今の口: `GET /api/repos`

渡す物は無い。

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `items[].ci_conclusion` | 文字 (空あり) | 無い時がある |
| `items[].ci_status` | 文字 (空あり) | 無い時がある |
| `items[].default_branch` | 文字 (空あり) | 無い時がある |
| `items[].fetch_error` | 文字 (空あり) | 無い時がある |
| `items[].fetched_at` | 文字 (空あり) | 無い時がある |
| `items[].html_url` | 文字 | 必ず |
| `items[].id` | 整数 | 必ず |
| `items[].last_commit_at` | 文字 (空あり) | 無い時がある |
| `items[].last_commit_message` | 文字 (空あり) | 無い時がある |
| `items[].name` | 文字 | 必ず |
| `items[].open_issue_count` | 整数 (空あり) | 無い時がある |
| `items[].open_pr_count` | 整数 (空あり) | 無い時がある |
| `items[].owner` | 文字 | 必ず |
| `token_set` | 真偽 | 必ず |

1 件も無い時: 「まだリポジトリがありません。URL か「持ち主/名前」を入れて足してください。」

前に GitHub から取った控えを返す。GitHub から来た時刻は ISO 8601、fetched_at は UTC の「YYYY-MM-DD HH:MM:SS」なので、画面の口が ISO 8601 に直して渡す。

## 行う

### `projects.add`

リポジトリを一覧に足し、GitHub から読む。段は `write`。使うパーツ: `project-add`

今の口: `POST /api/repos`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `url` | 文字 | 必須 | 入力欄「GitHub の URL か「持ち主/名前」」 |

答えの中身は使わない。行えたかどうかだけを見る。

断り:

- `リポジトリ URL または owner/name を入力してください`: GitHub の URL か「持ち主/名前」を入れてください。
- `GitHub の URL か owner/name 形式で入力してください`: GitHub の URL か「持ち主/名前」の形で入れてください。
- `時間の掛かる処理が重なっています。少し待ってから、もう一度試してください`: 時間の掛かる処理が重なっています。少し待ってから、もう一度試してください。

もうある時の語は「登録済みです: 持ち主/名前」で、名前が入るので言い換え表に書けない。

### `projects.refresh`

リポジトリ 1 つを GitHub から読み直す。段は `write`。使うパーツ: `project-list`

今の口: `POST /api/repos/{id}/refresh`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `id` | 整数 | 必須 | `{id}` |

答えの中身は使わない。行えたかどうかだけを見る。

断り:

- `invalid id`: 番号が正しくありません。一覧から開き直してください。
- `not_found`: このリポジトリは、もう一覧にありません。
- `時間の掛かる処理が重なっています。少し待ってから、もう一度試してください`: 時間の掛かる処理が重なっています。少し待ってから、もう一度試してください。

### `projects.refresh-all`

全部のリポジトリを GitHub から読み直す。段は `write`。使うパーツ: `project-list`

今の口: `POST /api/repos/refresh`

渡す物は無い。

答えの中身は使わない。行えたかどうかだけを見る。

断り:

- `時間の掛かる処理が重なっています。少し待ってから、もう一度試してください`: 時間の掛かる処理が重なっています。少し待ってから、もう一度試してください。

## 移る先

`#hub-database`、`#project`
