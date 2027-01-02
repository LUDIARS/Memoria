# 仕事ごとの AI とモデル (`settings-models`)

<!-- node ui/tools/build.mjs が作る。手で直さない -->

開く所: `#settings-models`

必須パーツ:

- `setting-model-list`: 仕事ごとに、速さと賢さの釣り合う AI を選びます。

## 読む

### `setting-models.list`

仕事ごとの、今の AI とモデル。段は `read`。使うパーツ: `setting-model-list`

**Memoria (C++) に、まだ口が無い。** 今の答えは、仕事の名前を鍵にした組で返すので、並びとして見せられない。仕事の日本語の名前も、今の画面のコード (ui/settings/model_rows.cpp) にだけある。 想定する口: `GET /api/llm/tasks`

渡す物は無い。

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `items[].label` | 文字 | 必ず |
| `items[].model` | 文字 | 必ず |
| `items[].models[].id` | 文字 | 必ず |
| `items[].models[].label` | 文字 | 必ず |
| `items[].provider` | 文字 | 必ず |
| `items[].provider_label` | 文字 | 必ず |
| `items[].task` | 文字 | 必ず |
| `providers` | 並び | 必ず |
| `providers[].key` | 文字 | 必ず |
| `providers[].label` | 文字 | 必ず |

1 件も無い時: 「選べる仕事がありません。」、「いまの AI には、選べるモデルがありません。」

断り:

- `admin authorization required`: Memoria を動かしている PC から開いた時だけ使えます。

C++ 版で使わない仕事 (task_review と task_triage) は出さない。models は、今の AI で選べる物。

## 行う

### `setting-models.save`

仕事 1 つの AI とモデルを決める。段は `write`。使うパーツ: `setting-model-list`

今の口: `PATCH /api/llm/config`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `provider` | 文字 | 必須 | 入力欄「AI」 |
| `model` | 文字 | 必須 | 入力欄「モデル」 |
| `task` | 文字 | 必須 | `{task}` |

答えの中身は使わない。行えたかどうかだけを見る。

断り:

- `admin authorization required`: Memoria を動かしている PC から開いた時だけ使えます。

画面の口は、平らな入力を受けて、今の口の形に組み直す。今の口は { tasks: { 仕事の名前: { provider, model } } } を受ける。今の口は、知らない名前も断らない。

## 移る先

`#settings-ai`
