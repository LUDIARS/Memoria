# 探した報告 (`search-report`)

<!-- node ui/tools/build.mjs が作る。手で直さない -->

見つかった記録を、種類ごとに読みます。

開く所: `#search-report`

受け取る値 (`#search-report?名前=値`): `id`

必須パーツ:

- `search-report`: どこに関わる記録が多いかを見て、元の記録を開くためです。

## 読む

### `search-reports.show`

報告 1 つ。段は `read`。使うパーツ: `search-report`

今の口: `GET /api/clever-search/reports/{id}`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `id` | 整数 | 必須 | `{$props.id\|num}` |

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `report.categories[].citations[].excerpt` | 文字 | 必ず |
| `report.categories[].citations[].occurredAt` | 文字 (空あり) | 無い時がある |
| `report.categories[].citations[].sourceId` | 文字 | 必ず |
| `report.categories[].citations[].sourceType` | `activity` `external_chat` `bookmark` `dig` `dictionary` `note` `diary` `weekly_report` `task` `implementation_note` | 必ず |
| `report.categories[].citations[].title` | 文字 | 必ず |
| `report.categories[].count` | 整数 | 必ず |
| `report.categories[].key` | 文字 | 必ず |
| `report.categories[].label` | 文字 | 必ず |
| `report.categories[].representatives[].excerpt` | 文字 | 必ず |
| `report.categories[].representatives[].occurredAt` | 文字 (空あり) | 無い時がある |
| `report.categories[].representatives[].sourceId` | 文字 | 必ず |
| `report.categories[].representatives[].sourceType` | `activity` `external_chat` `bookmark` `dig` `dictionary` `note` `diary` `weekly_report` `task` `implementation_note` | 必ず |
| `report.categories[].representatives[].title` | 文字 | 必ず |
| `report.categories[].sourceBreakdown[].count` | 整数 | 必ず |
| `report.categories[].sourceBreakdown[].sourceType` | `activity` `external_chat` `bookmark` `dig` `dictionary` `note` `diary` `weekly_report` `task` `implementation_note` | 必ず |
| `report.categories[].summary` | 文字 | 必ず |
| `report.createdAt` | ISO 8601 の時刻 | 必ず |
| `report.firstOccurredAt` | 文字 (空あり) | 無い時がある |
| `report.lastOccurredAt` | 文字 (空あり) | 無い時がある |
| `report.query` | 文字 | 必ず |
| `report.searchElapsedMs` | 数 | 必ず |
| `report.summary` | 文字 | 必ず |
| `report.timeline[].count` | 整数 | 必ず |
| `report.timeline[].month` | 文字 | 必ず |
| `report.totalHits` | 整数 | 必ず |
| `report.unavailable` | 文字の並び | 無い時がある |

1 件も無い時: 「ありません。」、「一致する記録はありませんでした。」

断り:

- `invalid report id`: 報告の番号が正しくありません。
- `report not found`: この報告は、もうありません。
- `local_only`: Memoria を動かしている PC からだけ使えます。

Memoria を動かしている PC からだけ使える。引用は何千件にもなる。時刻には、ISO 8601 の物と UTC の「YYYY-MM-DD HH:MM:SS」の物が混ざるので、画面の口がそろえる。

## 移る先

`#bookmark`、`#clever-search`、`#dictionary-entry`、`/ui/dig?open={sourceId}`
