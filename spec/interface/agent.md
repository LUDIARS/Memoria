# agent — 作業を AI に任せる API

任せる先のリポ (project) を登録し、任せた作業 (run) の様子を読む。仕組みは [feature/agent.md](../feature/agent.md) と
[feature/concordia-runner.md](../feature/concordia-runner.md)、表は [data/agent.md](../data/agent.md) にある。
作業を始める口 `POST /api/tasks/{id}/agent-run` は [task.md](task.md) に書く。

## 共通

全部の口に掛かる決まりは [common.md](common.md) にある。この文書の口には、特に書かなければ次が当てはまる。

| 項目 | 内容 |
|---|---|
| 版 | [common.md](common.md#運び方と版) |
| 認証と認可 | [`同じ端末`](common.md#来てよい相手) に加えて、loopback に直接来た同じ出所の要求か、`X-Memoria-Agent-Token` が `MEMORIA_AGENT_TOKEN` と同じ要求。違えば `403` で、`error` は `forbidden`、`detail` に理由が入る |
| 使う相手 | リポの中と、手元にあるほかのサービスの写しには、呼ぶ所が無い |
| `waitMs` | 1000 |
| 同時に進める数 | サービス全体の糸 (16 本) に従う |

- 鍵が効くのは、この端末の中継を通って来た要求だけになる。Tailscale の別の端末からの要求は、鍵が合っていても `同じ端末` の判定で断る。
- `{id}` が数でなければ、`404 not found` になる。

### run の状態

| `status` | 意味 | 埋まる項目 |
|---|---|---|
| `pending` | 行を作った。まだ始まっていない。委託では、承認か受け手を待っている | `prompt`、`log_path`、`started_at`。委託なら `summary` と、受け付けられた後は `concordia_session_id` |
| `running` | 動いている。端末のタブに頼んだもの (`mode` が `concordia`) は、頼み終えたことだけを示し、この先は変わらない | `pid` (分かれば)。Concordia なら `concordia_session_id` と `summary` |
| `done` | 終了コード 0 で終わった | `exit_code`、`finished_at`、`summary` |
| `failed` | 始められなかった、0 でない終了コード、30 分を過ぎた、本体が落ちて終わりを見届けられなかった | `finished_at`、`summary`。`exit_code` は、30 分を過ぎたときに `null` |
| `cancelled` | 人が止めたか、本体が終わるので打ち切った | `finished_at`、`summary` |

| 現在状態 | 操作・事前条件 | 処理と副作用 | 遷移先 | 応答・エラー | 再実行・復旧 |
|---|---|---|---|---|---|
| `running` (手元) | [止める](#agentruncancel) | 印を立てる。CLI を孫のプロセスまで止める | `cancelled` | `ok: true` | 可。止まった後は `ok: false` |
| `running` (端末のタブ) | 止める | 何もしない | 変更なし | `ok: false` | 端末のタブで終わらせる |
| `pending`、`running` (委託) | 止める | Concordia に取り下げを頼む | 承認の前なら `cancelled`。渡した後なら変わらず、`summary` に止められないと出る | `ok: true` | 渡した後は、Concordia の画面で止める |
| `pending`、`running` (委託) | 本体が終わるか落ちる | 何もしない。委託は続く | 変更なし | - | 次の起動で、続きから追う |
| `done`、`failed`、`cancelled` | 止める | 何もしない | 変更なし | `ok: false` | - |
| `running` (手元) | 本体が終わる | CLI を止める | `cancelled` | - | もう一度任せる。続きからは始めない |
| `pending`、`running` (手元) | 本体が突然落ちる | 次の起動で、終わりを見届けられなかったと書く | `failed` | - | もう一度任せる |

## Concordia への委託

設定 `llm.task_runner` を `delegation` にし、[サービス間の接続](service-link.md)を開くと、始めた作業を Concordia へ委託する。どちらかが無ければ、今までの動きのままになる。
端末のタブで始めてもらう `concordia` ([concordia-runner.md](../feature/concordia-runner.md)) とは別の値である。

- **持ち主が Concordia の画面で承認するまで、AI は動かない。** どの AI に任せるかも、承認のときに選ぶ。`agent` と `model` の指定は使わず、行の `agent` は `concordia` になる。
- リポの `name` は、Concordia に登録した名前か code と同じにする。違えば `failed` で、`summary` に直し方が出る。
- 頼む文は 7000 字 (UTF-16) まで。リポの決まりとタスクの詳細を合わせて超えれば、始める前に `400` で断る。
- つながらない間は、同じ頼みを、間を延ばしながら (最長 1 分) 送り直す。何度送っても、委託は 1 つになる。
- 終わりは push で届く。見守りは 24 時間ごとに張り直す。本体や Concordia が再起動しても、委託の番号で続きから追う。
- 作業のログは返らない。`log` には、状態の移り変わりと、受け手の報告だけが残る。

| Concordia の状態 | `status` |
|---|---|
| `awaiting-approval`、`queued` | `pending` |
| `running`、`unknown` (受け手の返事が途絶えた)、知らない値 | `running` |
| `done` | `done` |
| `failed`、`needs-human`、`rejected`、`expired` | `failed` |
| `dismissed`、`withdrawn` | `cancelled` |

## agent.project.list

`GET /api/agent-projects`。単発、副作用なし。登録したリポを、作った順に全部返す。

応答は `items[]`。一件は [project の形](#project-の形)。

## agent.project.create

`POST /api/agent-projects`。単発、副作用あり。任せる先のリポを登録する。

| 要求 | 型 | 必須 | 値域 |
|---|---|---|---|
| `name` | 文字列 | 必須 | 空白だけは不可 |
| `path` | 文字列 | 必須 | CLI を動かすフォルダー。空白だけは不可。絶対パスか、実際にあるかは、作業を始めるときに確かめる |
| `rules` | 文字列 | 任意 | 作業の文に足す決まり (Markdown)。文字列でなければ `null` |
| `default_agent` | 文字列 | 任意 | `claude_code`、`codex`、`gemini`。ほかの値と省いたときは `claude_code` |

応答は 201 と `project` ([project の形](#project-の形))。同じ `path` を 2 回送ると、2 つできる。

| エラー | 条件 |
|---|---|
| `400 name required` / `path required` | 無いか、空白だけ |

| 入力・状況 | 期待結果 |
|---|---|
| `{"name":"a","path":"b"}` | 201。始めるときに `project.path must be an absolute path` になる |

## agent.project.update

`PATCH /api/agent-projects/{id}`。単発、副作用あり。来た項目だけを替える。

項目は [agent.project.create](#agentprojectcreate) と同じ。`rules` は `null` で消せる。`name` と `path` は、空の文字列でも入る。
知らない `default_agent` は無視する。

応答は `project`。無ければ `404 not found`。

## agent.project.delete

`DELETE /api/agent-projects/{id}`。単発、副作用あり。登録だけを消す。任せた作業の行とログは残り、動いている作業も止まらない。

応答は `{ "ok": true }`、無ければ `404 not found`。

### project の形

`id`、`name`、`path`、`rules`、`default_agent`、`created_at`、`updated_at`。時刻は UTC の `YYYY-MM-DD HH:MM:SS`。

## agent.run.list

`GET /api/agent-runs`。単発、副作用なし。任せた作業を、始めた時刻の新しい順に返す。

| 要求 (query) | 型 | 必須 | 値域 |
|---|---|---|---|
| `task_id`、`project_id` | 数 | 任意 | 両方あれば、両方に合うもの |
| `limit` | 整数 | 任意 | 既定 100、最大 500 |

応答は `items[]`。一件は [run の形](#run-の形)。

## agent.run.read

`GET /api/agent-runs/{id}`。単発、副作用なし。

応答は `run` ([run の形](#run-の形)) と `running`。`running` は、この本体が手元の CLI を今動かしているかを示す。
Concordia に頼んだものと委託したものは、`run.status` が `running` でも `false` になる。無ければ `404 not found`。

## agent.run.log

`GET /api/agent-runs/{id}/log`。単発、副作用なし。作業のログの終わりを返す。動いている間も、そこまでの分を返す。

| 要求 (query) | 型 | 必須 | 値域 |
|---|---|---|---|
| `tail` | 整数 | 任意 | 終わりから何バイト読むか。既定 65536、最大 1048576。負の数は空になる |

応答は `run`、`running`、`log`。`log` は文字列で、ファイルが無ければ空。無い番号は `404 not found`。

| 入力・状況 | 期待結果 |
|---|---|
| 終わった作業を `tail=100` で読む | `log` は終わりの 100 バイト。途中で切れた文字は U+FFFD になる |

## agent.run.cancel

`POST /api/agent-runs/{id}/cancel`。単発、副作用あり。手元で動いている作業に止める印を付けるか、委託の取り下げを頼む。止まるまでは待たない。

応答は `{ "ok": true }`。止める相手が動いていなければ、200 のまま `{ "ok": false, "error": "not_running (…)" }`。無い番号は `404 not found`。

止まると、`status` は `cancelled` から `failed` に変わり、`exit_code` は `null` になる。

| 入力・状況 | 期待結果 |
|---|---|
| 動いている作業を止める | `ok: true`。少し後に [agent.run.read](#agentrunread) の `running` が `false` になる |
| 端末のタブに頼んだ作業を止める | 200 と `ok: false` |
| 承認を待つ委託を止める | `ok: true`。少し後に `cancelled` になる |

### run の形

| 項目 | 型 | 内容 |
|---|---|---|
| `id` | 整数 | 作業の番号 |
| `task_id`、`project_id` | 整数か `null` | 元のタスクと、任せた先。`project_id` の相手は消えていることがある |
| `agent`、`model` | 文字列 | `model` を指定しなければ、`claude_code` は `sonnet`、`codex` は `sol`、`gemini` は `gemini-2.5-flash` から決まる |
| `prompt` | 文字列 | CLI に渡した文の全体 |
| `status`、`exit_code` | 文字列、整数か `null` | [run の状態](#run-の状態) |
| `mode` | 文字列 | `local`、`concordia`、`delegation` |
| `concordia_session_id` | 文字列か `null` | Concordia のセッション。`delegation` では委託の番号 |
| `log_path` | 文字列 | ログのファイルの名前 |
| `pid` | 整数か `null` | プロセスの番号 |
| `summary` | 文字列か `null` | ログの終わりの 6 行、600 字まで。失敗の理由や、打ち切りの文が入ることもある |
| `started_at` | 文字列 | UTC の `YYYY-MM-DD HH:MM:SS` |
| `finished_at` | 文字列か `null` | UTC の `YYYY-MM-DDTHH:MM:SS.sssZ` |
