# 事業ロードマップの進み (`goal-roadmap`)

<!-- node ui/tools/build.mjs が作る。手で直さない -->

開く所: `#goal-roadmap`

必須パーツ:

- `goal-roadmap-list`: 事業ごとに、月の目標がどこまで進んだかを見ます。

## 読む

### `goals.roadmaps`

事業ロードマップの進み。段は `read`。使うパーツ: `goal-roadmap-list`

今の口: `GET /api/roadmaps`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `month` | 文字、7 文字まで | 任意 | `{$state.month}` |

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `availableMonths` | 文字の並び | 必ず |
| `count` | 整数 | 必ず |
| `errors` | 並び | 必ず |
| `errors[].message` | 文字 | 必ず |
| `errors[].repo` | 文字 | 必ず |
| `generated` | 文字 | 必ず |
| `lines[].contract.generated` | 形の決まらない値 | 無い時がある |
| `lines[].contract.grade` | 形の決まらない値 | 無い時がある |
| `lines[].contract.summary.violations` | 形の決まらない値 | 無い時がある |
| `lines[].coreCount` | 整数 | 必ず |
| `lines[].currentMonth` | 組 (空あり) | 必ず |
| `lines[].currentMonth.achievement` | 形の決まらない値 | 無い時がある |
| `lines[].currentMonth.goals[].done` | 形の決まらない値 | 無い時がある |
| `lines[].currentMonth.goals[].metric` | 形の決まらない値 | 無い時がある |
| `lines[].currentMonth.goals[].text` | 形の決まらない値 | 無い時がある |
| `lines[].currentMonth.theme` | 形の決まらない値 | 無い時がある |
| `lines[].goalDone` | 整数 | 必ず |
| `lines[].goalTotal` | 整数 | 必ず |
| `lines[].line.icon` | 形の決まらない値 | 無い時がある |
| `lines[].line.status` | 形の決まらない値 | 無い時がある |
| `lines[].line.subtitle` | 形の決まらない値 | 無い時がある |
| `lines[].line.title` | 形の決まらない値 | 無い時がある |
| `lines[].line.visibility` | 形の決まらない値 | 無い時がある |
| `lines[].memberCount` | 整数 | 必ず |
| `lines[].members[].completion` | 形の決まらない値 | 無い時がある |
| `lines[].members[].importance` | 形の決まらない値 | 無い時がある |
| `lines[].members[].mediumTermTarget` | 形の決まらない値 | 無い時がある |
| `lines[].members[].repo` | 形の決まらない値 | 無い時がある |
| `lines[].members[].role` | 形の決まらない値 | 無い時がある |
| `lines[].members[].status` | 形の決まらない値 | 無い時がある |
| `lines[].members[].statusLabel` | 形の決まらない値 | 無い時がある |
| `lines[].refMaturity` | 整数 (空あり) | 無い時がある |
| `lines[].repo` | 文字 | 必ず |
| `month` | 文字 | 必ず |

1 件も無い時: 「ロードマップ (roadmap- で始まるリポ) がまだありません。」、「この月の目標は決まっていません。」

断り:

- `month must be YYYY-MM`: 月を、2026-01 の形で入れてください。

月を渡さなければ今月。中身はリポのファイルをそのまま返すので、欄の型は決まっていない。置き場が無い時は 503 で、場所の入った文を返す。

## 移る先

`#goals`
