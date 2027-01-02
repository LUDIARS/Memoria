# 裏で進む作業 (`queue`)

<!-- node ui/tools/build.mjs が作る。手で直さない -->

要約、ディグ、日記などの、裏で順に進む作業です。

開く所: `#queue`

必須パーツ:

- `queue-waiting`: 頼んだ作業が進んでいるかを確かめます。
- `queue-history`: 終わったか、どこで失敗したかを確かめます。

## 読む

### `queue.show`

裏で進む作業の、待っている物と終わった物。段は `read`。使うパーツ: `queue-history`、`queue-waiting`

今の口: `GET /api/queue/items`

渡す物は無い。

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `ai_analysis.history` | 並び | 必ず |
| `ai_analysis.history[].date` | 文字 | 無い時がある |
| `ai_analysis.history[].domain` | 文字 | 無い時がある |
| `ai_analysis.history[].error` | 文字 (空あり) | 必ず |
| `ai_analysis.history[].finishedAt` | 時刻 (ミリ秒) (空あり) | 必ず |
| `ai_analysis.history[].seq` | 整数 | 必ず |
| `ai_analysis.history[].startedAt` | 時刻 (ミリ秒) (空あり) | 必ず |
| `ai_analysis.history[].status` | `queued` `running` `done` `error` | 必ず |
| `ai_analysis.history[].title` | 文字 (空あり) | 無い時がある |
| `ai_analysis.history[].url` | 文字 | 無い時がある |
| `ai_analysis.history[].weekStart` | 文字 | 無い時がある |
| `ai_analysis.items` | 並び | 必ず |
| `ai_analysis.items[].date` | 文字 | 無い時がある |
| `ai_analysis.items[].domain` | 文字 | 無い時がある |
| `ai_analysis.items[].enqueuedAt` | 時刻 (ミリ秒) (空あり) | 必ず |
| `ai_analysis.items[].seq` | 整数 | 必ず |
| `ai_analysis.items[].startedAt` | 時刻 (ミリ秒) (空あり) | 必ず |
| `ai_analysis.items[].status` | `queued` `running` `done` `error` | 必ず |
| `ai_analysis.items[].title` | 文字 (空あり) | 無い時がある |
| `ai_analysis.items[].url` | 文字 | 無い時がある |
| `ai_analysis.items[].weekStart` | 文字 | 無い時がある |
| `diary.history` | 並び | 必ず |
| `diary.history[].date` | 文字 | 無い時がある |
| `diary.history[].domain` | 文字 | 無い時がある |
| `diary.history[].error` | 文字 (空あり) | 必ず |
| `diary.history[].finishedAt` | 時刻 (ミリ秒) (空あり) | 必ず |
| `diary.history[].seq` | 整数 | 必ず |
| `diary.history[].startedAt` | 時刻 (ミリ秒) (空あり) | 必ず |
| `diary.history[].status` | `queued` `running` `done` `error` | 必ず |
| `diary.history[].title` | 文字 (空あり) | 無い時がある |
| `diary.history[].url` | 文字 | 無い時がある |
| `diary.history[].weekStart` | 文字 | 無い時がある |
| `diary.items` | 並び | 必ず |
| `diary.items[].date` | 文字 | 無い時がある |
| `diary.items[].domain` | 文字 | 無い時がある |
| `diary.items[].enqueuedAt` | 時刻 (ミリ秒) (空あり) | 必ず |
| `diary.items[].seq` | 整数 | 必ず |
| `diary.items[].startedAt` | 時刻 (ミリ秒) (空あり) | 必ず |
| `diary.items[].status` | `queued` `running` `done` `error` | 必ず |
| `diary.items[].title` | 文字 (空あり) | 無い時がある |
| `diary.items[].url` | 文字 | 無い時がある |
| `diary.items[].weekStart` | 文字 | 無い時がある |
| `dig.history` | 並び | 必ず |
| `dig.history[].date` | 文字 | 無い時がある |
| `dig.history[].domain` | 文字 | 無い時がある |
| `dig.history[].error` | 文字 (空あり) | 必ず |
| `dig.history[].finishedAt` | 時刻 (ミリ秒) (空あり) | 必ず |
| `dig.history[].seq` | 整数 | 必ず |
| `dig.history[].startedAt` | 時刻 (ミリ秒) (空あり) | 必ず |
| `dig.history[].status` | `queued` `running` `done` `error` | 必ず |
| `dig.history[].title` | 文字 (空あり) | 無い時がある |
| `dig.history[].url` | 文字 | 無い時がある |
| `dig.history[].weekStart` | 文字 | 無い時がある |
| `dig.items` | 並び | 必ず |
| `dig.items[].date` | 文字 | 無い時がある |
| `dig.items[].domain` | 文字 | 無い時がある |
| `dig.items[].enqueuedAt` | 時刻 (ミリ秒) (空あり) | 必ず |
| `dig.items[].seq` | 整数 | 必ず |
| `dig.items[].startedAt` | 時刻 (ミリ秒) (空あり) | 必ず |
| `dig.items[].status` | `queued` `running` `done` `error` | 必ず |
| `dig.items[].title` | 文字 (空あり) | 無い時がある |
| `dig.items[].url` | 文字 | 無い時がある |
| `dig.items[].weekStart` | 文字 | 無い時がある |
| `domain.history` | 並び | 必ず |
| `domain.history[].date` | 文字 | 無い時がある |
| `domain.history[].domain` | 文字 | 無い時がある |
| `domain.history[].error` | 文字 (空あり) | 必ず |
| `domain.history[].finishedAt` | 時刻 (ミリ秒) (空あり) | 必ず |
| `domain.history[].seq` | 整数 | 必ず |
| `domain.history[].startedAt` | 時刻 (ミリ秒) (空あり) | 必ず |
| `domain.history[].status` | `queued` `running` `done` `error` | 必ず |
| `domain.history[].title` | 文字 (空あり) | 無い時がある |
| `domain.history[].url` | 文字 | 無い時がある |
| `domain.history[].weekStart` | 文字 | 無い時がある |
| `domain.items` | 並び | 必ず |
| `domain.items[].date` | 文字 | 無い時がある |
| `domain.items[].domain` | 文字 | 無い時がある |
| `domain.items[].enqueuedAt` | 時刻 (ミリ秒) (空あり) | 必ず |
| `domain.items[].seq` | 整数 | 必ず |
| `domain.items[].startedAt` | 時刻 (ミリ秒) (空あり) | 必ず |
| `domain.items[].status` | `queued` `running` `done` `error` | 必ず |
| `domain.items[].title` | 文字 (空あり) | 無い時がある |
| `domain.items[].url` | 文字 | 無い時がある |
| `domain.items[].weekStart` | 文字 | 無い時がある |
| `meal.history` | 並び | 必ず |
| `meal.history[].date` | 文字 | 無い時がある |
| `meal.history[].domain` | 文字 | 無い時がある |
| `meal.history[].error` | 文字 (空あり) | 必ず |
| `meal.history[].finishedAt` | 時刻 (ミリ秒) (空あり) | 必ず |
| `meal.history[].seq` | 整数 | 必ず |
| `meal.history[].startedAt` | 時刻 (ミリ秒) (空あり) | 必ず |
| `meal.history[].status` | `queued` `running` `done` `error` | 必ず |
| `meal.history[].title` | 文字 (空あり) | 無い時がある |
| `meal.history[].url` | 文字 | 無い時がある |
| `meal.history[].weekStart` | 文字 | 無い時がある |
| `meal.items` | 並び | 必ず |
| `meal.items[].date` | 文字 | 無い時がある |
| `meal.items[].domain` | 文字 | 無い時がある |
| `meal.items[].enqueuedAt` | 時刻 (ミリ秒) (空あり) | 必ず |
| `meal.items[].seq` | 整数 | 必ず |
| `meal.items[].startedAt` | 時刻 (ミリ秒) (空あり) | 必ず |
| `meal.items[].status` | `queued` `running` `done` `error` | 必ず |
| `meal.items[].title` | 文字 (空あり) | 無い時がある |
| `meal.items[].url` | 文字 | 無い時がある |
| `meal.items[].weekStart` | 文字 | 無い時がある |
| `page.history` | 並び | 必ず |
| `page.history[].date` | 文字 | 無い時がある |
| `page.history[].domain` | 文字 | 無い時がある |
| `page.history[].error` | 文字 (空あり) | 必ず |
| `page.history[].finishedAt` | 時刻 (ミリ秒) (空あり) | 必ず |
| `page.history[].seq` | 整数 | 必ず |
| `page.history[].startedAt` | 時刻 (ミリ秒) (空あり) | 必ず |
| `page.history[].status` | `queued` `running` `done` `error` | 必ず |
| `page.history[].title` | 文字 (空あり) | 無い時がある |
| `page.history[].url` | 文字 | 無い時がある |
| `page.history[].weekStart` | 文字 | 無い時がある |
| `page.items` | 並び | 必ず |
| `page.items[].date` | 文字 | 無い時がある |
| `page.items[].domain` | 文字 | 無い時がある |
| `page.items[].enqueuedAt` | 時刻 (ミリ秒) (空あり) | 必ず |
| `page.items[].seq` | 整数 | 必ず |
| `page.items[].startedAt` | 時刻 (ミリ秒) (空あり) | 必ず |
| `page.items[].status` | `queued` `running` `done` `error` | 必ず |
| `page.items[].title` | 文字 (空あり) | 無い時がある |
| `page.items[].url` | 文字 | 無い時がある |
| `page.items[].weekStart` | 文字 | 無い時がある |
| `summary.history` | 並び | 必ず |
| `summary.history[].date` | 文字 | 無い時がある |
| `summary.history[].domain` | 文字 | 無い時がある |
| `summary.history[].error` | 文字 (空あり) | 必ず |
| `summary.history[].finishedAt` | 時刻 (ミリ秒) (空あり) | 必ず |
| `summary.history[].seq` | 整数 | 必ず |
| `summary.history[].startedAt` | 時刻 (ミリ秒) (空あり) | 必ず |
| `summary.history[].status` | `queued` `running` `done` `error` | 必ず |
| `summary.history[].title` | 文字 (空あり) | 無い時がある |
| `summary.history[].url` | 文字 | 無い時がある |
| `summary.history[].weekStart` | 文字 | 無い時がある |
| `summary.items` | 並び | 必ず |
| `summary.items[].date` | 文字 | 無い時がある |
| `summary.items[].domain` | 文字 | 無い時がある |
| `summary.items[].enqueuedAt` | 時刻 (ミリ秒) (空あり) | 必ず |
| `summary.items[].seq` | 整数 | 必ず |
| `summary.items[].startedAt` | 時刻 (ミリ秒) (空あり) | 必ず |
| `summary.items[].status` | `queued` `running` `done` `error` | 必ず |
| `summary.items[].title` | 文字 (空あり) | 無い時がある |
| `summary.items[].url` | 文字 | 無い時がある |
| `summary.items[].weekStart` | 文字 | 無い時がある |
| `weekly.history` | 並び | 必ず |
| `weekly.history[].date` | 文字 | 無い時がある |
| `weekly.history[].domain` | 文字 | 無い時がある |
| `weekly.history[].error` | 文字 (空あり) | 必ず |
| `weekly.history[].finishedAt` | 時刻 (ミリ秒) (空あり) | 必ず |
| `weekly.history[].seq` | 整数 | 必ず |
| `weekly.history[].startedAt` | 時刻 (ミリ秒) (空あり) | 必ず |
| `weekly.history[].status` | `queued` `running` `done` `error` | 必ず |
| `weekly.history[].title` | 文字 (空あり) | 無い時がある |
| `weekly.history[].url` | 文字 | 無い時がある |
| `weekly.history[].weekStart` | 文字 | 無い時がある |
| `weekly.items` | 並び | 必ず |
| `weekly.items[].date` | 文字 | 無い時がある |
| `weekly.items[].domain` | 文字 | 無い時がある |
| `weekly.items[].enqueuedAt` | 時刻 (ミリ秒) (空あり) | 必ず |
| `weekly.items[].seq` | 整数 | 必ず |
| `weekly.items[].startedAt` | 時刻 (ミリ秒) (空あり) | 必ず |
| `weekly.items[].status` | `queued` `running` `done` `error` | 必ず |
| `weekly.items[].title` | 文字 (空あり) | 無い時がある |
| `weekly.items[].url` | 文字 | 無い時がある |
| `weekly.items[].weekStart` | 文字 | 無い時がある |
| `wordcloud.history` | 並び | 必ず |
| `wordcloud.history[].date` | 文字 | 無い時がある |
| `wordcloud.history[].domain` | 文字 | 無い時がある |
| `wordcloud.history[].error` | 文字 (空あり) | 必ず |
| `wordcloud.history[].finishedAt` | 時刻 (ミリ秒) (空あり) | 必ず |
| `wordcloud.history[].seq` | 整数 | 必ず |
| `wordcloud.history[].startedAt` | 時刻 (ミリ秒) (空あり) | 必ず |
| `wordcloud.history[].status` | `queued` `running` `done` `error` | 必ず |
| `wordcloud.history[].title` | 文字 (空あり) | 無い時がある |
| `wordcloud.history[].url` | 文字 | 無い時がある |
| `wordcloud.history[].weekStart` | 文字 | 無い時がある |
| `wordcloud.items` | 並び | 必ず |
| `wordcloud.items[].date` | 文字 | 無い時がある |
| `wordcloud.items[].domain` | 文字 | 無い時がある |
| `wordcloud.items[].enqueuedAt` | 時刻 (ミリ秒) (空あり) | 必ず |
| `wordcloud.items[].seq` | 整数 | 必ず |
| `wordcloud.items[].startedAt` | 時刻 (ミリ秒) (空あり) | 必ず |
| `wordcloud.items[].status` | `queued` `running` `done` `error` | 必ず |
| `wordcloud.items[].title` | 文字 (空あり) | 無い時がある |
| `wordcloud.items[].url` | 文字 | 無い時がある |
| `wordcloud.items[].weekStart` | 文字 | 無い時がある |

1 件も無い時: 「ありません。」

断り:

- `same-machine access required`: Memoria を動かしている PC から開いた時だけ使えます。

列ごとに、いま動いている物が頭に来る。番号 (seq) は列の中でだけ重ならない。終わった物は再起動で消える。外側にも、ブックマークの要約の列と同じ欄が並ぶ。アプリの分類の列は入っていない。

## 移る先

`#hub-ai`
