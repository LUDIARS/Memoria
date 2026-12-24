# blackbox — 判断とルールの API

天気などの判断を記録し、人の OK と NG でルールを育てる。仕組みは [feature/blackbox.md](../feature/blackbox.md)、
表は [data/blackbox.md](../data/blackbox.md)、使っている所は [feature/weather-multisource.md](../feature/weather-multisource.md) にある。

## 共通

全部の口に掛かる決まりは [common.md](common.md) にある。この文書の口には、特に書かなければ次が当てはまる。

| 項目 | 内容 |
|---|---|
| 版 | [common.md](common.md#運び方と版) |
| 認証と認可 | [`同じ端末`](common.md#来てよい相手) |
| 使う相手 | [blackbox.decision.list](#blackboxdecisionlist) と [blackbox.decision.judge](#blackboxdecisionjudge) は `browser`。ルールの口は、リポの中と、手元にあるほかのサービスの写しに、呼ぶ所が無い |
| `waitMs` | 1000 |
| 同時に進める数 | サービス全体の糸 (8 本) に従う |

全部の口が単発。判断そのものはこの文書の口では行わず、天気の口などが中で行う。時刻は UTC の `YYYY-MM-DDTHH:MM:SS.sssZ`。

### ルールの状態

| `state` | 意味 |
|---|---|
| `candidate` | LLM が出した候補。判断には使わず、LLM か `auto` のルールの答えと比べて数える |
| `trial` | 判断に使う。毎回、人の OK か NG を待つ |
| `auto` | 判断に使う。人には聞かない |
| `retired` | 使わない。同じ中身の候補も、もう受け付けない |

| 現在状態 | 操作・事前条件 | 処理と副作用 | 遷移先 | 応答・エラー | 再実行・復旧 |
|---|---|---|---|---|---|
| `candidate` | 判断との一致が 3 回になり、食い違いが無い | 回数を足す | `trial` | - | 本体が中で行う |
| `candidate` | 食い違いが 2 回になる | 回数を足す | `retired` | - | 本体が中で行う |
| `trial` | [OK](#blackboxdecisionjudge) が 3 回になる | `approvals` を足す | `auto` | `rule` | 重ねると、もう一度数える |
| どれでも | NG が 3 回になる | `rejections` を足す | `retired` | `rule` | 重ねると、もう一度数える |
| どれでも | [状態を替える](#blackboxruleupdate) | 状態だけを書く。回数は残る | 選んだ状態 | `rule` | 可。同じ値になる |

`retired` から `trial` に戻しても回数は残るので、次の NG 1 回で `retired` に戻る。

## blackbox.decision.list

`GET /api/blackbox/decisions`。単発、副作用なし。人の OK か NG を待っている判断を、新しい順に返す。

| 要求 (query) | 型 | 必須 | 値域 |
|---|---|---|---|
| `domain` | 文字列 | 任意 | 判断の種類。省くと全部 |
| `limit` | 整数 | 任意 | 既定 50、1 から 200。小数は 500 になる |

`status` を渡しても使わない。待っているものだけを返す。

応答は `items[]`。

| 項目 | 型 | 内容 |
|---|---|---|
| `id`、`domain` | 整数、文字列 | 番号と、判断の種類 |
| `input` | 何でも | 判断の元の材料 |
| `features` | オブジェクト | ルールが見る値 |
| `output` | 何でも | 判断の結果 |
| `source`、`ruleId` | 文字列、文字列か `null` | `rule` か `llm` と、使ったルール |
| `confidence`、`rationale` | 数、文字列 | 確かさと、理由の文 |
| `status`、`verdict` | 文字列、`null` | `pending_review` と `null` |
| `shadow[]` | 配列 | 候補との比べ (`ruleId`、`agreed`) |
| `createdAt`、`reviewedAt` | 文字列、`null` | - |

## blackbox.decision.judge

`POST /api/blackbox/decisions/{id}/verdict`。単発、副作用あり。判断に OK か NG を付け、ルールの回数を進める。

| 要求 | 型 | 必須 | 値域 |
|---|---|---|---|
| `verdict` | 文字列 | 必須 | `ok` か `ng` |

| 応答 | 型 | 内容 |
|---|---|---|
| `ok` | 真偽 | `true` |
| `rule` | オブジェクトか `null` | ルールの判断なら、回数を足した後の [ルールの形](#ルールの形)。LLM の判断か、ルールが消えていれば `null` |

- ルールの判断なら、そのルールの `approvals` か `rejections` を 1 足す。
- LLM の判断への NG は、それと比べた候補の一致と食い違いを数え直す。OK は、判断に印を付けるだけ。
- 済んだ判断にもう一度送ると、回数がもう一度進む。前の回数は戻さない。送り直す前に [blackbox.decision.list](#blackboxdecisionlist) を読む。

| エラー | 条件 |
|---|---|
| `400 invalid id` | 整数でない |
| `400 verdict must be 'ok' or 'ng'` | `verdict` が違う |
| `404 decision not found` | 判断が無い |

| 入力・状況 | 期待結果 |
|---|---|
| `approvals` が 2 の `trial` のルールの判断に `ok` | `rule.state` は `auto` |
| LLM の判断に `ok` | `rule` は `null`。待っている一覧から消える |

## blackbox.rule.list

`GET /api/blackbox/rules`。単発、副作用なし。`domain` を渡すと、その種類のルールを返す。省くと `weather.will_rain` と `weather.likely_place` だけを返す。

応答は `rules[]`。一件は [ルールの形](#ルールの形) に、条件を読める文にした `whenText` を足したもの。`priority` の大きい順、同じなら古い順。

## blackbox.rule.create

`POST /api/blackbox/rules`。単発、副作用あり。人が書いたルールを足す。

| 要求 | 型 | 必須 | 値域 |
|---|---|---|---|
| `domain` | 文字列 | 必須 | 空は不可。知らない種類でも入る |
| `description` | 文字列 | 必須 | 空でもよい |
| `when` | オブジェクト | 必須 | [条件の形](#条件の形) |
| `output` | 何でも | 任意 | 条件が合ったときの答え。省くと `null` |
| `confidence`、`priority` | 数 | 任意 | 既定 0.7 と 0。範囲は確かめない |
| `state` | 文字列 | 任意 | 4 つの状態のどれか。省くか違う値なら `trial` |

応答は 200 で `ok: true` と `rule`。同じ中身を 2 回送ると、2 つできる。

| エラー | 条件 |
|---|---|
| `400 domain required` / `description required` | 無い |
| `400 invalid when: …` | 条件の形が違う。理由が続く |

| 入力・状況 | 期待結果 |
|---|---|
| `when` が `{"op":"cmp","feature":"maxPop","cmp":">=","value":70}` | 200。`source` は `manual`、`state` は `trial` |

## blackbox.rule.update

`POST /api/blackbox/rules/{id}/toggle`。単発、副作用あり。ルールの状態を、選んだものにする。今の状態を逆にするのではないので、重ねてよい。

| 要求 | 型 | 必須 | 値域 |
|---|---|---|---|
| `state` | 文字列 | `enabled` が無ければ必須 | `candidate`、`trial`、`auto`、`retired` |
| `enabled` | 真偽 | `state` が無ければ必須 | 前の版の書き方。`true` は `trial`、`false` は `retired` |

応答は `ok: true` と `rule`。

| エラー | 条件 |
|---|---|
| `400 state must be one of …` | どちらも無いか、違う値 |
| `404 rule not found` | ルールが無い |

### ルールの形

| 項目 | 型 | 内容 |
|---|---|---|
| `id`、`domain`、`description` | 文字列 | `id` は UUID |
| `when`、`output` | オブジェクト、何でも | 条件と答え |
| `confidence`、`priority` | 数 | 確かさと、使う順 |
| `state` | 文字列 | [ルールの状態](#ルールの状態) |
| `source` | 文字列 | `manual` か `llm` |
| `approvals`、`rejections` | 整数 | OK と NG の数 |
| `shadowAgreements`、`shadowConflicts` | 整数 | 候補のときの、一致と食い違いの数 |
| `proposals` | 整数 | 同じ中身が出された回数 |
| `fingerprint` | 文字列 | 条件と答えから作る印。同じ中身を見分ける |
| `createdAt`、`updatedAt` | 文字列 | - |

### 条件の形

| `op` | 項目 | 合うとき |
|---|---|---|
| `cmp` | `feature`、`cmp` (`>`、`>=`、`<`、`<=`、`==`、`!=`)、`value` (数、文字列、真偽) | 値がある。大小は、数どうしのときだけ |
| `in` | `feature`、`values` (数か文字列。1 つ以上) | どれかと同じ |
| `and`、`or` | `clauses` (1 つ以上) | 全部、どれか |
| `not` | `clause` | 中が合わない |

重ねてよい深さは 8。書いていない項目は落とす。
