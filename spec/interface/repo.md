# repo — GitHub のリポの見張り

登録したリポの、開いている PR と issue、最後のコミット、CI の結果を控えて見せる。正本は `native/server/src/repo_watch/`。

## 共通

全部の口に当てはまる決まり (来てよい相手、本文の上限、`error` の形、停止中の答え) は [common.md](common.md) にある。
この文書の API に共通する項目は次のとおり。各節には、ここと違う所だけを書く。

| 項目 | 内容 |
|---|---|
| 版 | 1。項目の追加は互換、名前と意味の変更は互換でない |
| 認証と認可 | `同じ端末` |
| 使う相手 | `browser` (画面 `/ui/database/projects`) |
| `waitMs` | 1000 |

## 形

- `RepoCard`: `id, provider, owner, name, html_url, default_branch, open_pr_count, open_issue_count, last_commit_sha, last_commit_message, last_commit_url, last_commit_at, ci_status, ci_conclusion, ci_url, ci_workflow_name, ci_run_at, fetched_at, fetch_error, sort_order, created_at` と、新しい順に 5 件の `items`。
- `RepoItem`: `kind` (`pr` か `issue`)、`number, title, html_url, state, author, updated_at`。

GitHub の鍵は、日記の設定の `github_token`、無ければ `MEMORIA_GH_TOKEN` を使う。鍵の値は返さない。

## repo.list

| 項目 | 内容 |
|---|---|
| 目的 | 見張っているリポを一覧する |
| 口 | `GET /api/repos` |
| 副作用 | なし |

要求の項目は無い。

成功は `200 { items: RepoCard[], providers: { key, label }[], token_set:真偽 }`。GitHub には聞かず、控えを返す。

| 入力・状況 | 期待結果 |
|---|---|
| 無い | `items: []` |

## repo.item.list

| 項目 | 内容 |
|---|---|
| 目的 | 控えた PR と issue を読む |
| 口 | `GET /api/repos/{id}/items` |
| 副作用 | なし |
| 使う相手 | 今は呼ぶ所が無い |

| 項目 | 型 | 必須 | 値域 |
|---|---|---|---|
| `limit` | 数 | 任意 | 既定 50、1〜50 |

成功は `200 { items: RepoItem[] }`。

| `code` (今は HTTP の番号と `error`) | `retryable` | 条件 | 復旧 |
|---|---|---|---|
| 400 `invalid id` | 0 | 番号が数でない | 番号を直す |
| 404 `not_found` | 0 | その番号が無い | 一覧を読み直す |

| 入力・状況 | 期待結果 |
|---|---|
| 控えが無い | `{ items: [] }` |

## repo.commit.list

| 項目 | 内容 |
|---|---|
| 目的 | 新しいコミットを GitHub に聞く |
| 口 | `GET /api/repos/{id}/commits` |
| 副作用 | なし |
| `waitMs` | 10000。GitHub に 1 回、9 秒まで聞く |

| 項目 | 型 | 必須 | 値域 |
|---|---|---|---|
| `limit` | 数 | 任意 | 既定 10、1〜30 |

成功は `200 { items: { sha, message, html_url, author, when }[], error }`。`error` は文字列か null。GitHub が断ったときも 200 で、`items` は空、`error` に理由を入れる。

| `code` (今は HTTP の番号と `error`) | `retryable` | 条件 | 復旧 |
|---|---|---|---|
| 400 `invalid id` | 0 | 番号が数でない | 番号を直す |
| 404 `not_found` | 0 | その番号が無い | 一覧を読み直す |

| 入力・状況 | 期待結果 |
|---|---|
| GitHub が 401 | `items` は空、`error` に理由 |

## repo.create

| 項目 | 内容 |
|---|---|
| 目的 | リポを見張りに加える |
| 口 | `POST /api/repos` |
| 答え方 | [チェーン](chain.md) |
| 副作用 | 行を足し、控えを作る |
| `timeoutMs` | 65000。`repo` の 30 秒と、並列の 4 つの 30 秒と余裕 |
| `retainMs` | 3600000 |
| `durable` | `true`。行は残る |
| `cancel` | `cooperative`。足した行は残る |
| 同時に進める数 | 4。超えたら `CHAIN_BUSY` |

### 要求

| 項目 | 型 | 必須 | 値域 |
|---|---|---|---|
| `url` | 文字列 | 必須 | GitHub の URL、`git@github.com:…`、`owner/name` |

### チェーンの形

```text
repo-create
├─ save                      行を足す
├─ repo        after save    リポの今を聞く
├─ commit      after repo    最後のコミット
├─ pulls       after repo    開いている PR
├─ issues      after repo    開いている issue
└─ ci          after repo    CI の結果
```

| 単位 | `after` | 必須 | 結果 | 失敗の理由 | 実行する所 | 目安の時間 |
|---|---|---|---|---|---|---|
| `save` | - | 必須 | `item:RepoCard` | `duplicate` (再試行不可) | 自分 | 0.01 秒、上限 1 秒 |
| `repo` | `save` | 任意 | `default_branch:文字列` | `github-refused` (利用の制限のときだけ再試行可)、`github-unreachable` (再試行可) | 自分から GitHub | 0.4 秒、上限 30 秒 |
| `commit` | `repo` | 任意 | `last_commit_*` | `github-refused` (利用の制限のときだけ再試行可)、`github-unreachable` (再試行可) | 自分から GitHub | 0.4 秒、上限 30 秒 |
| `pulls` | `repo` | 任意 | `open_pr_count, items:RepoItem[]` | `github-refused` (利用の制限のときだけ再試行可)、`github-unreachable` (再試行可) | 自分から GitHub | 0.4 秒、上限 30 秒 |
| `issues` | `repo` | 任意 | `open_issue_count, items:RepoItem[]` | `github-refused` (利用の制限のときだけ再試行可)、`github-unreachable` (再試行可) | 自分から GitHub | 0.4 秒、上限 30 秒 |
| `ci` | `repo` | 任意 | `ci_*` | `github-refused` (利用の制限のときだけ再試行可)、`github-unreachable` (再試行可) | 自分から GitHub | 0.4 秒、上限 30 秒 |

- 深さは 2。単位の数は 7。
- GitHub に届かなくても、根は `succeeded`。登録はできているから。
- `repo` の後の 4 つは並列に進める。一つが失敗しても、ほかは止めず、`fetch_error` に理由を残す。
- `repo` が失敗したら、`fetch_error` だけを書き、前に取れた中身と `fetched_at` を残す。
- 失敗した項目は、前の値と、前に控えた PR・issue を残す。
- `repo` が読めなければ、その先の 4 つは作らない。

### 応答とエラー

成功の `data` は `item:RepoCard`。

| `code` (今は HTTP の番号と `error`) | `retryable` | 条件 | 復旧 |
|---|---|---|---|
| 400 `GitHub の URL か owner/name 形式で入力してください` | 0 | 読めない形 | 直す |
| 409 `登録済みです: …` | 0 | 今の口で、同じリポがある。チェーンでは `save` が `duplicate` で失敗する | 足さない |
| `CHAIN_BUSY` | 1 | 同じ仕事が動いている | 終わるのを待つ |

### 状態と受け入れケース

固有の状態は無い。受付、読み直し、取消、期限は「ステートフルプロセスチェーン」の「状態と操作」に従う。

| 入力・状況 | 期待結果 |
|---|---|
| GitHub がすぐ答える | `succeeded` の応答一つ |
| 2 秒かかる | 1 秒で `pending`、残りは push |
| 無いリポを足す | `repo` が `github-refused` (404)、行は残り `fetch_error` に理由 |

### 切り替え

| 項目 | 内容 |
|---|---|
| 今の口 | GitHub に最大 5 回聞き終わるまで答えない (最大 60 秒)。`201 { item }` |
| 今の相手 | `/ui/database/projects` |
| 変わること | 1 秒で答え、項目が一つずつ埋まる |
| 並べて動かす間 | `ctx` が無ければ今の答え。呼ぶ側がすべてチェーンへ移るまで、今の口を残す。消す前に、このサービスの持ち主に確かめる |

## repo.delete

| 項目 | 内容 |
|---|---|
| 目的 | 見張りをやめる |
| 口 | `DELETE /api/repos/{id}` |
| 副作用 | 行と控えを消す |
| 使う相手 | 今は呼ぶ所が無い |

要求の項目は無い。

成功は `200 { ok }`。無い番号なら `ok: false`。

| `code` (今は HTTP の番号と `error`) | `retryable` | 条件 | 復旧 |
|---|---|---|---|
| 400 `invalid id` | 0 | 番号が数でない | 番号を直す |

| 入力・状況 | 期待結果 |
|---|---|
| 2 回目 | `{ ok: false }` |

## repo.refresh

| 項目 | 内容 |
|---|---|
| 目的 | 一つのリポを取り直す |
| 口 | `POST /api/repos/{id}/refresh` |
| 答え方 | [チェーン](chain.md) |
| 副作用 | 控えを書き換える |
| 使う相手 | 今は呼ぶ所が無い |
| `timeoutMs` | 65000。`repo.create` と同じ |
| `retainMs` | 3600000 |
| `durable` | `true` |
| `cancel` | `cooperative` |
| 同時に進める数 | 4。超えたら `CHAIN_BUSY` |

### 要求

要求の項目は無い。

### チェーンの形

```text
repo-refresh
├─ repo                      リポの今を聞く
├─ commit      after repo    最後のコミット
├─ pulls       after repo    開いている PR
├─ issues      after repo    開いている issue
└─ ci          after repo    CI の結果
```

| 単位 | `after` | 必須 | 結果 | 失敗の理由 | 実行する所 | 目安の時間 |
|---|---|---|---|---|---|---|
| `repo` | - | 任意 | `default_branch:文字列` | `github-refused` (利用の制限のときだけ再試行可)、`github-unreachable` (再試行可) | 自分から GitHub | 0.4 秒、上限 30 秒 |
| `commit` | `repo` | 任意 | `last_commit_*` | `github-refused` (利用の制限のときだけ再試行可)、`github-unreachable` (再試行可) | 自分から GitHub | 0.4 秒、上限 30 秒 |
| `pulls` | `repo` | 任意 | `open_pr_count, items:RepoItem[]` | `github-refused` (利用の制限のときだけ再試行可)、`github-unreachable` (再試行可) | 自分から GitHub | 0.4 秒、上限 30 秒 |
| `issues` | `repo` | 任意 | `open_issue_count, items:RepoItem[]` | `github-refused` (利用の制限のときだけ再試行可)、`github-unreachable` (再試行可) | 自分から GitHub | 0.4 秒、上限 30 秒 |
| `ci` | `repo` | 任意 | `ci_*` | `github-refused` (利用の制限のときだけ再試行可)、`github-unreachable` (再試行可) | 自分から GitHub | 0.4 秒、上限 30 秒 |

- 深さは 2。単位の数は 6。
- `repo` の後の 4 つは並列に進める。一つが失敗しても、ほかは止めず、`fetch_error` に理由を残す。
- `repo` が失敗したら、`fetch_error` だけを書き、前に取れた中身と `fetched_at` を残す。
- 失敗した項目は、前の値と、前に控えた PR・issue を残す。
- `repo` が読めなければ、その先の 4 つは作らない。

### 応答とエラー

成功の `data` は `item:RepoCard`。`repo` が読めなければ、根は `repo-unreadable` (再試行可) で失敗する。GitHub でないリポは `unsupported-provider`。

| `code` (今は HTTP の番号と `error`) | `retryable` | 条件 | 復旧 |
|---|---|---|---|
| 400 `invalid id` | 0 | 番号が数でない | 番号を直す |
| 404 `not_found` | 0 | その番号が無い | 一覧を読み直す |
| `CHAIN_BUSY` | 1 | 同じ仕事が動いている | 終わるのを待つ |

### 状態と受け入れケース

固有の状態は無い。受付、読み直し、取消、期限は「ステートフルプロセスチェーン」の「状態と操作」に従う。

| 入力・状況 | 期待結果 |
|---|---|
| すぐ終わる | `succeeded` の応答一つ |
| GitHub が遅い | 1 秒で `pending` |
| `ci` だけ 403 | `ci` は `failed`、根は `succeeded` |

### 切り替え

| 項目 | 内容 |
|---|---|
| 今の口 | 終わるまで最大 60 秒答えない。GitHub の失敗も 200 で、`item.fetch_error` に入れる |
| 今の相手 | なし |
| 変わること | 1 秒で答える。失敗は `failed` で分かる |
| 並べて動かす間 | `ctx` が無ければ今の答え。呼ぶ側がすべてチェーンへ移るまで、今の口を残す。消す前に、このサービスの持ち主に確かめる |

## repo.refresh-all

| 項目 | 内容 |
|---|---|
| 目的 | 全部のリポを取り直す |
| 口 | `POST /api/repos/refresh` |
| 答え方 | [チェーン](chain.md) |
| 副作用 | 控えを書き換える |
| `timeoutMs` | 610000。リポ 36 件を 4 件ずつ、1 件 65 秒で 585 秒と余裕 |
| `retainMs` | 3600000 |
| `durable` | `true` |
| `cancel` | `cooperative` |
| 同時に進める数 | 1。超えたら `CHAIN_BUSY` |

### 要求

要求の項目は無い。

### チェーンの形

```text
repo-refresh-all
└─ repo-refresh × リポの数 (上限 200、並列 4)   一つのリポを取り直す (下は repo.refresh の木)
```

| 単位 | `after` | 必須 | 結果 | 失敗の理由 | 実行する所 | 目安の時間 |
|---|---|---|---|---|---|---|
| `repo-refresh`。`key` はリポの `id` | - | 任意 | `item:RepoCard` | [`repo.refresh`](#reporefresh) の根と同じ。利用の制限に当たった後は `rate-limited` (再試行可) | 自分 (`repo.refresh`) | 1.5 秒、上限 65 秒 |

- 深さは 3。単位の数は最大 217 (根 1、36 件 × 6)。36 件を超えたら、リポの中の単位は見せずに、リポごとに 1 つにする。200 件を超えたら、控えの古い順に 200 件。
- GitHub の利用の制限に当たらないように、リポを始める間を 200 ms 空ける。利用の制限 (429 か、残りが 0 の 403) に当たったら、残りは聞かずに `rate-limited` で終え、前の控えを残す。

### 応答とエラー

成功の `data` は `updated:整数, failed:整数`。

| `code` (今は HTTP の番号と `error`) | `retryable` | 条件 | 復旧 |
|---|---|---|---|
| `CHAIN_BUSY` | 1 | 同じ仕事が動いている | 終わるのを待つ |

### 状態と受け入れケース

固有の状態は無い。受付、読み直し、取消、期限は「ステートフルプロセスチェーン」の「状態と操作」に従う。

| 入力・状況 | 期待結果 |
|---|---|
| リポが無い | `succeeded`、0 |
| 10 件で 15 秒かかる | 1 秒で `pending`、リポごとに push |
| 1 件が 404 | その単位だけ `failed`、根は `succeeded` |

### 切り替え

| 項目 | 内容 |
|---|---|
| 今の口 | リポを 1 件ずつ取り直し、全部終わるまで答えない (最大で 件数 × 60 秒)。`200 { items }` |
| 今の相手 | `/ui/database/projects` |
| 変わること | 1 秒で答え、リポごとに届く |
| 並べて動かす間 | `ctx` が無ければ今の答え。呼ぶ側がすべてチェーンへ移るまで、今の口を残す。消す前に、このサービスの持ち主に確かめる |
