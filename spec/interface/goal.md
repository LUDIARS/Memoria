# goal — 目標の記録の API

毎朝 7 時に残した目標の状態を、月ごとに読む。目標そのものは [task.md](task.md) の口で扱い、正本は Actio にある。

## 共通

全部の口に掛かる決まりは [common.md](common.md) にある。

| 項目 | 内容 |
|---|---|
| 版 | [common.md](common.md#運び方と版) |
| 認証と認可 | [`同じ端末`](common.md#来てよい相手) |
| 使う相手 | `browser` |

## goal.evaluation.list

ひと月の記録を、目標ごとに日付の順で返す。

| 項目 | 内容 |
|---|---|
| 目的 | 画面が、個別の目標の下に、日ごとの状態を並べる |
| 口 | `GET /api/goal-evals`。`ctx` を付けるときは、同じ path の `POST`。チェーン。題名を Actio から引く間、待つ |
| 副作用 | なし |
| `timeoutMs` | 20000。Actio の 15 秒に、記録を読む分を足した |
| `durable` | `false` |

| 要求 (query) | 型 | 必須 | 値域 |
|---|---|---|---|
| `month` | 文字列 | 任意 | `YYYY-MM`。省くと、この端末の時間帯での今月。形は確かめず、記録の日付の頭と比べる。空にすると全部の月になる。`ctx` を付けたときは、`YYYY-MM` のほかを `MEMORIA_INVALID_ARGUMENT` で断る (全部の月は、封筒に入る大きさを超えうる) |

```text
goal-evaluations
├─ records        記録を読む          ┐ 並列
└─ titles         題名を Actio で引く ┘
```

| 単位 | `after` | 必須 | 結果 | 失敗の理由 | 実行する所 | 目安の時間 |
|---|---|---|---|---|---|---|
| `records` | - | 必須 | `count:整数` | `storage-failed` (再試行可、`none`) | 自分 (DB) | 1 秒、上限 5 秒 |
| `titles` | - | 任意 | `tasks:整数` | `actio-unavailable` (再試行可、`none`) | `actio` の `GET /api/tasks` | 1 秒、上限 15 秒 |

深さは 2、単位は 3。成功の `data` は `items[]`。一件は次の項目を持つ。

| 項目 | 型 | 内容 |
|---|---|---|
| `id` | 整数 | 記録の番号 |
| `goal_id` | 整数 | 目標のタスクの番号 |
| `date` | 文字列 | `YYYY-MM-DD` |
| `status` | 文字列 | その朝のタスクの `status` |
| `evaluated_at` | 文字列 | UTC の `YYYY-MM-DD HH:MM:SS` |
| `goal_title` | 文字列か `null` | 今の題名。タスクが消えたか、題名を引けなければ `null` |

根の失敗は `child-failed` だけ。同時に進めるのは 2 つまでで、超えたら `CHAIN_BUSY`。

| 入力・状況 | 期待結果 |
|---|---|
| Actio が 1 秒以内に答える | `succeeded` の応答一つ |
| Actio が遅い | 1 秒で `pending`。`titles` が終わると push で終端が届く |
| Actio に届かない | `titles` は `failed`、根は `succeeded`。`goal_title` は全部 `null` |
| 記録の無い月 | `items` は空 |

| 切り替え | 内容 |
|---|---|
| 今の口 | 同じ path。題名を引き終わるまで答えない。応答はオブジェクトでなく配列そのもの |
| 今の相手 | 画面 (`ui/goals/own_goals_view.cpp`) |
| 変わること | Actio に届かなくても記録が読める。`GET` は 500 になる。配列が `items` の中に入る |
| 並べて動かす間 | 画面が新しい口に替わるまで今の応答を残す |

記録は、朝 7 時 0 分台に一度だけ取る。その時に本体が止まっているか、Actio に届かなければ、その日の行は無い。
