# task — タスク API

タスクの正本は Actio にあり、この口は Actio の `/api/tasks` へ中継する。番号だけは Memoria が整数を割り振って控える。正本は `native/server/src/tasks/`。

## 共通

全部の口に当てはまる決まり (来てよい相手、本文の上限、`error` の形、停止中の答え) は [common.md](common.md) にある。
この文書の API に共通する項目は次のとおり。各節には、ここと違う所だけを書く。

| 項目 | 内容 |
|---|---|
| 版 | 1。項目の追加は互換、名前と意味の変更は互換でない |
| 認証と認可 | `既知の端末` |
| 使う相手 | `browser` (画面 `/ui/tasks`、`/ui/goals`)、`mcp`、`extension`、`discord` (Memoria の中の Bot)、`concordia`、`genius`。相手ごとの違いは各節に書く |
| `waitMs` | 10000 |
| 待ちの割り振り | `/api/tasks` と `/api/tasks/categories` の口は、Actio を待つ時間を、要求の全体で 9 秒までにする。呼ぶ側は 10 秒待てばよい。時間切れの書き込みは、Actio に済んでいることがある |

## TaskRow

`id, title, details, status, kind, creator_type, due_at, category, created_at, updated_at, share_actio, shared_at, shared_origin`。

- `id` は Memoria の整数。Actio の ID とは違う。
- `status` は `todo`、`doing`、`done`。`kind` は `task` か `goal` (中長期で達成したい目標)。`creator_type` は `human` か `ai`。
- `due_at` は UTC の ISO 8601 か `YYYY-MM-DDTHH:MM`、または null。
- `category` は、カンマで区切った複数の値 (例 `開発, 学習`)。
- `share_actio` はいつも 1、`shared_origin` はいつも `actio`。正本が Actio だから。

## task.list

| 項目 | 内容 |
|---|---|
| 目的 | タスクと目標を一覧する |
| 口 | `GET /api/tasks` |
| 副作用 | なし |
| 使う相手 | `browser`、`mcp`、`discord`、`concordia` (C++ の版は Actio を直に読む)、`genius` (30 秒で諦める) |

| 項目 | 型 | 必須 | 値域 |
|---|---|---|---|
| `status` | 文字列 | 任意 | `todo`、`doing`、`done`。ほかの値は無いものとする |
| `kind` | 文字列 | 任意 | `task` (既定)、`goal`、`all` |
| `limit` | 数 | 任意 | 既定 100、最大 200 |
| `offset` | 数 | 任意 | 既定 0 |

成功は `200 { items: TaskRow[] }`。順は、状態、期限、作った時刻。応答に `x-memoria-task-backend: actio` を付ける。Actio からは全部を読み、Memoria が切り出すので、`limit` を小さくしても速くならない。

項目の名前は `items`。`tasks` を読む相手 (`concordia` の TS の版の `src/memoria/client.ts`) は、いつも空になる。

| `code` (今は HTTP の番号と `error`) | `retryable` | 条件 | 復旧 |
|---|---|---|---|
| 502 `Actio に届きません` など | 1 | Actio が 9 秒で答えない (`Actio が時間内に答えません`)、2xx 以外を返した (`Actio が 503 を返しました`)、答えが読めない、または `ACTIO_URL` が正しくない。詳しい理由はログに残る | Actio を確かめて、出し直す |

| 入力・状況 | 期待結果 |
|---|---|
| `kind=all&limit=200` | 目標も含めて 200 件まで |
| Actio が止まっている | 502 |

## task.create

| 項目 | 内容 |
|---|---|
| 目的 | タスクか目標を作る |
| 口 | `POST /api/tasks` |
| 副作用 | Actio にタスクを作る。日記のメモと、行動の記録に 1 行ずつ足す |
| 使う相手 | `browser`、`mcp`、`extension`、`discord`、`concordia` |

| 項目 | 型 | 必須 | 値域 |
|---|---|---|---|
| `title` | 文字列 | 必須 | 空白を除いて 1 文字以上 |
| `details` | 文字列 | 任意 |  |
| `status` | 文字列 | 任意 | 既定 `todo` |
| `kind` | 文字列 | 任意 | `goal` 以外は `task` |
| `creator_type` | 文字列 | 任意 | `ai` 以外は `human` |
| `due_at` | 文字列 | 任意 |  |
| `category` | 文字列 | 任意 |  |
| `share_actio` | 真偽 | 任意 | 今は意味が無い |
| `request_key` | 文字列 | 任意 | 英数字と `.` `_` `:` `-` の 1〜128 文字。出し直しでも同じ値を送る |

成功は `201 { task: TaskRow }`。

`request_key` は、Actio の `sourceRef` になる。同じ鍵の 2 度目は、Actio が前に作ったタスクを返すので、二重にできない。日記のメモと行動の記録も 1 度だけ足す (新しい 1000 個の鍵まで。再起動で忘れる)。鍵を書かなければ、出し直すと二重にできる。Node 版は `request_key` を無視する。

| `code` (今は HTTP の番号と `error`) | `retryable` | 条件 | 復旧 |
|---|---|---|---|
| 400 `title required` | 0 | `title` が無いか空 | 題名を入れる |
| 400 `request_key must be …` | 0 | `request_key` の形が違う | 形を直す |
| 502 `Actio に届きません` など | 1 | Actio が 9 秒で答えない (`Actio が時間内に答えません`)、2xx 以外を返した (`Actio が 503 を返しました`)、答えが読めない、または `ACTIO_URL` が正しくない。詳しい理由はログに残る | Actio を確かめて、出し直す |

| 入力・状況 | 期待結果 |
|---|---|
| 題名だけ送る | `todo` の `task` ができる |
| Actio が作った後に答えが切れる | 502 になり、タスクは残る。同じ `request_key` で出し直すと、同じタスクが返る |

## task.edit

| 項目 | 内容 |
|---|---|
| 目的 | タスクを変える |
| 口 | `PATCH /api/tasks/{id}` |
| 副作用 | Actio のタスクを変える。人が作ったものなら、日記のメモと行動の記録にも足す |
| 使う相手 | `browser`、`mcp`、`discord` |

| 項目 | 型 | 必須 | 値域 |
|---|---|---|---|
| `title`、`details`、`category` | 文字列 | 任意 | `category` は null も可 |
| `status`、`kind` | 文字列 | 任意 | 知らない値は無視する |
| `due_at` | 文字列か null | 任意 | 空は null と同じ |
| `share_actio` | 真偽 | 任意 | 今は意味が無い |

成功は `200 { task: TaskRow }`。AI の作ったタスクの期限を変えると、`creator_type` は `human` になる。

| `code` (今は HTTP の番号と `error`) | `retryable` | 条件 | 復旧 |
|---|---|---|---|
| 404 `not found` | 0 | その番号が無い | 一覧を読み直す |
| 500 `task disappeared` | 0 | 変える途中で消えた | 一覧を読み直す |
| 502 `Actio に届きません` など | 1 | Actio が 9 秒で答えない (`Actio が時間内に答えません`)、2xx 以外を返した (`Actio が 503 を返しました`)、答えが読めない、または `ACTIO_URL` が正しくない。詳しい理由はログに残る | Actio を確かめて、出し直す |

| 入力・状況 | 期待結果 |
|---|---|
| `{ status: "done" }` | 完了が日記に残る |
| 同じ要求を 2 回送る | 2 回目は記録に足さない (`status` のとき) |

## task.delete

| 項目 | 内容 |
|---|---|
| 目的 | タスクを消す |
| 口 | `DELETE /api/tasks/{id}` |
| 副作用 | Actio のタスクを消す |
| 使う相手 | `browser` |

要求の項目は無い。

成功は `200 { ok: true }`。

| `code` (今は HTTP の番号と `error`) | `retryable` | 条件 | 復旧 |
|---|---|---|---|
| 404 `not found` | 0 | その番号が無い | 一覧を読み直す |
| 502 `Actio に届きません` など | 1 | Actio が 9 秒で答えない (`Actio が時間内に答えません`)、2xx 以外を返した (`Actio が 503 を返しました`)、答えが読めない、または `ACTIO_URL` が正しくない。詳しい理由はログに残る | Actio を確かめて、出し直す |

| 入力・状況 | 期待結果 |
|---|---|
| 2 回目 | 404 |

## task.category.list

| 項目 | 内容 |
|---|---|
| 目的 | 分類の候補を読む |
| 口 | `GET /api/tasks/categories` |
| 副作用 | なし |
| 使う相手 | `browser`、`extension` |

要求の項目は無い。

成功は `200 { items: string[], suggestions: { repos: string[] } }`。`suggestions.repos` は、[見張っているリポ](repo.md)の `owner/name`。画面が入力の候補に使う。

| `code` (今は HTTP の番号と `error`) | `retryable` | 条件 | 復旧 |
|---|---|---|---|
| 502 `Actio に届きません` など | 1 | Actio が 9 秒で答えない (`Actio が時間内に答えません`)、2xx 以外を返した (`Actio が 503 を返しました`)、答えが読めない、または `ACTIO_URL` が正しくない。詳しい理由はログに残る | Actio を確かめて、出し直す |

| 入力・状況 | 期待結果 |
|---|---|
| リポを見張っていない | `repos: []` |

## task.category.create

| 項目 | 内容 |
|---|---|
| 目的 | 分類を足す |
| 口 | `POST /api/tasks/categories` |
| 副作用 | Actio の分類を足す |
| 使う相手 | `browser` |

| 項目 | 型 | 必須 | 値域 |
|---|---|---|---|
| `name` | 文字列 | 必須 | 空白を除いて 1 文字以上 |

成功は `201 { items: string[] }`。

| `code` (今は HTTP の番号と `error`) | `retryable` | 条件 | 復旧 |
|---|---|---|---|
| 400 `name required` | 0 | 空 | 直す |
| 502 `Actio に届きません` など | 1 | Actio が 9 秒で答えない (`Actio が時間内に答えません`)、2xx 以外を返した (`Actio が 503 を返しました`)、答えが読めない、または `ACTIO_URL` が正しくない。詳しい理由はログに残る | Actio を確かめて、出し直す |

| 入力・状況 | 期待結果 |
|---|---|
| ある名前 | 増えない |

## task.category.delete

| 項目 | 内容 |
|---|---|
| 目的 | 分類を消す |
| 口 | `DELETE /api/tasks/categories/{name}` |
| 副作用 | Actio の分類を消す |
| 使う相手 | `browser` |

要求の項目は無い。

成功は `200 { items: string[] }`。`{name}` は、ほかの口と同じく 1 回符号化して送る (Node 版は 2 回復号する)。

| `code` (今は HTTP の番号と `error`) | `retryable` | 条件 | 復旧 |
|---|---|---|---|
| 502 `Actio に届きません` など | 1 | Actio が 9 秒で答えない (`Actio が時間内に答えません`)、2xx 以外を返した (`Actio が 503 を返しました`)、答えが読めない、または `ACTIO_URL` が正しくない。詳しい理由はログに残る | Actio を確かめて、出し直す |

| 入力・状況 | 期待結果 |
|---|---|
| `開発` | 一覧から消える |

## task.share

| 項目 | 内容 |
|---|---|
| 目的 | 前の版で、Actio へ写すのに使っていた口。今は正本が Actio なので何もしない |
| 口 | `POST /api/tasks/{id}/share/actio` |
| 副作用 | なし |
| 使う相手 | `browser` |

要求の項目は無い。

成功は `200 { ok: true, already_in_actio: true, task: TaskRow }`。

| `code` (今は HTTP の番号と `error`) | `retryable` | 条件 | 復旧 |
|---|---|---|---|
| 404 `not found` | 0 | その番号が無い | 一覧を読み直す |
| 502 `Actio に届きません` など | 1 | Actio が 9 秒で答えない (`Actio が時間内に答えません`)、2xx 以外を返した (`Actio が 503 を返しました`)、答えが読めない、または `ACTIO_URL` が正しくない。詳しい理由はログに残る | Actio を確かめて、出し直す |

| 入力・状況 | 期待結果 |
|---|---|
| いつでも | 2 つ目は作られない |

## task.agent-run.start

| 項目 | 内容 |
|---|---|
| 目的 | タスクを、コーディングのエージェントに任せる |
| 口 | `POST /api/tasks/{id}/agent-run` |
| 答え方 | [チェーン](chain.md) と、今の答え方 |
| 認証と認可 | `同じ端末` のうえで、直接の loopback か、`x-memoria-agent-token`。そうでなければ 403 `forbidden` |
| 副作用 | `agent_runs` に行を足し、エージェントを動かす。プロジェクトのファイルが変わりうる。日記にも残る |
| 使う相手 | 今は呼ぶ所が無い |
| `waitMs` | 1000 |
| `timeoutMs` | 86400000 (24 時間)。手元のエージェントは 30 分で止まる。委託は承認を待つので、期限が来ても続く。新しい `chain` か [`chain.running`](chain.md#chainrunning) で見直す |
| `retainMs` | 3600000 |
| `durable` | `true`。行と記録のファイルは残る。再起動したら `interrupted` にする。委託そのものは続き、本体が続きから追う |
| `cancel` | `cooperative`。エージェントのプロセスを止めるか、委託を取り下げる。取り下げられない委託は、見るのだけをやめる |
| 同時に進める数 | 64。超えたら `CHAIN_BUSY`。手元のエージェントは 8 までで、超えたら `prepare` が `launch-failed` |

### 要求

| 項目 | 型 | 必須 | 値域 |
|---|---|---|---|
| `project_id` | 数 | 必須 | 登録したプロジェクト ([agent.md](agent.md)) |
| `agent` | 文字列 | 任意 | `claude_code` など。省くとプロジェクトの既定。委託では使わない |
| `model` | 文字列 | 任意 | 省くとエージェントの既定。委託では使わない |

### チェーンの形

```text
agent-run
├─ prepare                   行を作り、起動する (委託なら、頼み始める)
└─ work      after prepare   エージェントが終わるのを待つ
```

| 単位 | `after` | 必須 | 結果 | 失敗の理由 | 実行する所 | 目安の時間 |
|---|---|---|---|---|---|---|
| `prepare` | - | 必須 | `run_id:整数, mode:文字列` | `launch-failed` (再試行可) | 自分の子プロセス、または `concordia` | 1 秒 |
| `work` | `prepare` | 必須 | `exit_code:整数か null, summary:文字列` (600 文字まで) | `agent-failed`、`agent-cancelled` (どちらも再試行不可。変わったファイルは残る)、`timed_out` | 自分の子プロセス、または `concordia` | 10 分。委託は、承認を待つ間も含む |

- 深さは 2。単位の数は 3。
- `work` が失敗しても、変わったファイルは戻さない。根の `effect` は `unknown` にする。
- 途中の出力と、委託の様子は [agent.md](agent.md) の口で読む。
- Concordia に頼んで端末のタブで動かすもの (`mode` が `concordia`) は、頼み終えたところで `work` も終わる。

### 応答とエラー

チェーンの成功の `data` は `run` (`id, status, mode, exit_code, summary, finished_at`)。今の答え方の `201 { run }` は、行の全部 (`id, task_id, project_id, agent, model, prompt, status, exit_code, log_path, pid, summary, started_at, finished_at, mode, concordia_session_id`)。

| `code` (今は HTTP の番号と `error`) | `retryable` | 条件 | 復旧 |
|---|---|---|---|
| 404 `task not found`、`project not found` | 0 | 番号が無い | 一覧を読み直す |
| 400 `project_id required` | 0 | 無いか 0 | 入れる |
| 400 `project.path does not exist: …`、`project.path must be an absolute path` | 0 | プロジェクトの場所が違う | 設定を直す |
| 400 `頼む文が長すぎます…`、`プロジェクトの名前は…`、`タスクに題が無い…` | 0 | 委託で、Concordia が受けない形 | 文か名前を直す |
| 400 `Concordia への委託は…` | 0 | 委託を選んだのに、[サービス間の接続](service-link.md)が閉じている | 接続を設定するか、`llm.task_runner` を戻す |
| 400 `too many agent runs (max 8)` (新しい口では `CHAIN_BUSY`) | 1 | 8 件動いている | 終わるのを待つ |
| 403 `forbidden` | 0 | 別の端末から、鍵が無い | `x-memoria-agent-token` を付ける |

### 状態と受け入れケース

固有の状態は無い。受付、読み直し、取消、期限は「ステートフルプロセスチェーン」の「状態と操作」に従う。

| 入力・状況 | 期待結果 |
|---|---|
| エージェントが見つからない | `prepare` と根が `failed`、`launch-failed` |
| 10 分かかる | 1 秒で `pending`。`prepare` の結果が入っている。終わりは push で届く |
| エージェントが終了コード 1 で終わる | `work` と根が `failed` |
| 委託が Concordia で承認され、作業が終わる | `work` と根が `succeeded`。`summary` に、受け手の報告が入る |
| 委託の途中で取り消す | 承認の前なら、委託も取り下げる |

### 切り替え

| 項目 | 内容 |
|---|---|
| 今の口 | `201 { run }` をすぐ返し、終わりは `GET /api/agent-runs/{id}` を読み直して知る。端末のタブに任せた行 (`mode` が `concordia`) は、終わりを受け取る口が無いので `running` のまま残る。Actio を引くのに 15 秒かかることがある |
| 今の相手 | なし |
| 変わること | 終わりと失敗が push で届く。`llm.task_runner` を `delegation` にすると、Concordia に任せた分も終わる |
| 並べて動かす間 | 呼ぶ側がすべて新しい口へ移るまで、今の口を残す。消す前に、このサービスの持ち主に確かめる |
