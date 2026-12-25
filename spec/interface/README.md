# `spec/interface/` — Memoria の API

Memoria の外から呼ばれる口の一覧。書式は AIFormat の [`FORMAT_API.md`](https://github.com/LUDIARS/AIFormat/blob/main/FORMAT_API.md) に従う。
全部の口に共通の決まり (来てよい相手、大きさ、エラー、仕事を頼む口) は [common.md](common.md) にある。

- **正本は C++ の版 (`native/server/src`)。** 本番の切り替えまでは Node の版 (`server/`) も動く。違いは
  [plan/cpp-port-handover.md](../plan/cpp-port-handover.md) にある。
- HTTP の口は 387、WebSocket が 1 ある (2026-12-25 に組み立てた本体の口の表を書き出して数え、チェーンの 2 本を足した)。
  下の一覧は 380 行で、中継のように、同じ扱いの口を一行にまとめたものがある。チェーンの候補は 76。
- 口を足す、変える、消すときは、同じ PR でこの一覧と領域の文書を直す。
- 使う相手の `-` は、このリポと、手元で読めた LUDIARS のリポに、呼ぶ所が見つからなかったもの。非公開のリポは見ていない。

| 使う相手 | 内容 |
|---|---|
| `browser` | C++ の画面 (`native/server/src/ui`) と、その JS |
| `chrome-extension` | このリポの `extension/` |
| `memoria-mcp`、`memoria-hook` | このリポの `native/mcp` の MCP サーバーと、Claude Code・Codex・git のフック |
| `memoria`、`desktop` | 本体の中から自分の口を呼ぶ所と、デスクトップの常駐 |
| `concordia`、`genius`、`actio`、`legatus`、`corpus`、`excubitor`、`volputas` | LUDIARS のほかのサービス |

## 一覧

### 死活、紹介、失敗の記録

[health.md](health.md)

| 名前 | 口 | 答え方 | `waitMs` / `timeoutMs` | 副作用 | 使う相手 |
|---|---|---|---|---|---|
| [`health.read`](health.md#healthread) | `GET /api/health` | 単発 | 1000 / - | なし | `excubitor` |
| [`metrics.memory.read`](health.md#metricsmemoryread) | `GET /api/metrics/memory` | 単発 | 1000 / - | なし | `excubitor` (catalog に書いたときだけ) |
| [`corpus.manifest.read`](health.md#corpusmanifestread) | `GET /.well-known/corpus-service.json` | 単発 | 1000 / - | なし | `corpus` |
| [`error-log.read`](health.md#error-logread) | `GET /api/error-log` | 単発 | 1000 / - | なし | `browser` |

### 長い仕事の進み具合

[chain.md](chain.md)。続きは `WebSocket /ws/locations` に相乗りして届く。

| 名前 | 口 | 答え方 | `waitMs` / `timeoutMs` | 副作用 | 使う相手 |
|---|---|---|---|---|---|
| [`chain.read`](chain.md#chainread) | `GET /api/chains/{chain}/{call}` | 単発 | 1000 / - | なし | `browser` |
| [`chain.cancel`](chain.md#chaincancel) | `POST /api/chains/{chain}/{call}/cancel` | 単発 | 1000 / - | あり | `browser` |

### 活動、使ったアプリ、ゲーム

[activity.md](activity.md)

| 名前 | 口 | 答え方 | `waitMs` / `timeoutMs` | 副作用 | 使う相手 |
|---|---|---|---|---|---|
| [`activity.event.record`](activity.md#activityeventrecord) | `POST /api/activity/event` | 単発 | 1000 / - | あり | `memoria-hook`、`browser` |
| [`activity.event.list`](activity.md#activityeventlist) | `GET /api/activity/events` | 単発 | 1000 / - | なし | `browser`、`genius` |
| [`activity.app.totals`](activity.md#activityapptotals) | `GET /api/activity/apps` | 単発 | 1000 / - | なし | `browser`、`genius` |
| [`activity.app.recent`](activity.md#activityapprecent) | `GET /api/activity/apps/recent` | 単発 | 1000 / - | なし | - |
| [`activity.app.sample`](activity.md#activityappsample) | `POST /api/activity/apps/sample-now` | 単発 | 1000 / - | あり | - |
| [`activity.game.list`](activity.md#activitygamelist) | `GET /api/activity/games` | 単発 | 1000 / - | なし | `browser`、`genius` |
| [`activity.work-time.read`](activity.md#activitywork-timeread) | `GET /api/activity/work-time` | 単発 | 1000 / - | なし | `browser`、`genius`、`corpus` |
| [`activity.settings.read`](activity.md#activitysettingsread) | `GET /api/activity/settings` | 単発 | 1000 / - | なし | `browser` |
| [`activity.settings.update`](activity.md#activitysettingsupdate) | `PATCH /api/activity/settings` | 単発 | 1000 / - | あり | `browser` |
| [`application.list`](activity.md#applicationlist) | `GET /api/activity/applications` | 単発 | 1000 / - | なし | `browser` |
| [`application.update`](activity.md#applicationupdate) | `PATCH /api/activity/applications/{processName}` | 単発 | 1000 / - | あり | `browser` |
| [`application.classify`](activity.md#applicationclassify) | `POST /api/activity/applications/{processName}/classify-now` | チェーン (運び方は未確定) | 1000 / 70000 | あり | `browser` |
| [`steam.game.list`](activity.md#steamgamelist) | `GET /api/activity/steam/recent` | 単発 | 1000 / - | なし | `browser` |
| [`steam.snapshot.take`](activity.md#steamsnapshottake) | `POST /api/activity/steam/sample-now` | チェーン (運び方は未確定) | 1000 / 20000 | あり | `browser` |
| [`steam.name.resolve`](activity.md#steamnameresolve) | `POST /api/activity/steam/resolve-now` | チェーン (運び方は未確定) | 1000 / 340000 | あり | `browser` |

### AI に任せる作業

[agent.md](agent.md)

| 名前 | 口 | 答え方 | `waitMs` / `timeoutMs` | 副作用 | 使う相手 |
|---|---|---|---|---|---|
| [`agent.project.list`](agent.md#agentprojectlist) | `GET /api/agent-projects` | 単発 | 1000 / - | なし | - |
| [`agent.project.create`](agent.md#agentprojectcreate) | `POST /api/agent-projects` | 単発 | 1000 / - | あり | - |
| [`agent.project.update`](agent.md#agentprojectupdate) | `PATCH /api/agent-projects/{id}` | 単発 | 1000 / - | あり | - |
| [`agent.project.delete`](agent.md#agentprojectdelete) | `DELETE /api/agent-projects/{id}` | 単発 | 1000 / - | あり | - |
| [`agent.run.list`](agent.md#agentrunlist) | `GET /api/agent-runs` | 単発 | 1000 / - | なし | - |
| [`agent.run.read`](agent.md#agentrunread) | `GET /api/agent-runs/{id}` | 単発 | 1000 / - | なし | - |
| [`agent.run.log`](agent.md#agentrunlog) | `GET /api/agent-runs/{id}/log` | 単発 | 1000 / - | なし | - |
| [`agent.run.cancel`](agent.md#agentruncancel) | `POST /api/agent-runs/{id}/cancel` | 単発 | 1000 / - | あり | - |

### AI の記事と助言

[ai-hub.md](ai-hub.md)

| 名前 | 口 | 答え方 | `waitMs` / `timeoutMs` | 副作用 | 使う相手 |
|---|---|---|---|---|---|
| [`ai.article.import`](ai-hub.md#aiarticleimport) | `PUT /api/ai/articles/imports/{key}` | 単発 | 1000 / - | あり | `concordia` |
| [`ai.article.list`](ai-hub.md#aiarticlelist) | `GET /api/ai/articles` | 単発 | 1000 / - | なし | `browser` |
| [`ai.article.read`](ai-hub.md#aiarticleread) | `GET /api/ai/articles/{id}` | 単発 | 1000 / - | なし | - |
| [`ai.article.export`](ai-hub.md#aiarticleexport) | `GET /api/ai/articles/{id}/export.md` | 単発 | 1000 / - | なし | `browser` |
| [`ai.article.repair`](ai-hub.md#aiarticlerepair) | `POST /api/ai/articles/repair-bodies` | 単発 | 1000 / - | あり | - |
| [`ai.article.retag`](ai-hub.md#aiarticleretag) | `POST /api/ai/articles/retag` | チェーン (運び方は未確定) | 1000 / 1850000 | あり | - |
| [`ai.article.transcribe`](ai-hub.md#aiarticletranscribe) | `POST /api/ai/articles/{id}/transcribe` | チェーン (運び方は未確定) | 1000 / 26000 | あり | `browser` |
| [`ai.tag.list`](ai-hub.md#aitaglist) | `GET /api/ai/tags` | 単発 | 1000 / - | なし | `browser` |
| [`ai.seed.list`](ai-hub.md#aiseedlist) | `GET /api/ai/seeds` | 単発 | 1000 / - | なし | `browser` |
| [`ai.seed.write`](ai-hub.md#aiseedwrite) | `POST /api/ai/seeds/{id}/request` | チェーン (運び方は未確定) | 1000 / 370000 | あり | `browser` |
| [`ai.seed.dismiss`](ai-hub.md#aiseeddismiss) | `POST /api/ai/seeds/{id}/dismiss` | 単発 | 1000 / - | あり | `browser` |
| [`ai.digest.candidates`](ai-hub.md#aidigestcandidates) | `GET /api/ai/digest/candidates` | 単発 | 1000 / - | なし | `browser` |
| [`ai.digest.generate`](ai-hub.md#aidigestgenerate) | `POST /api/ai/digest/run-now` | チェーン (運び方は未確定) | 1000 / 560000 | あり | `browser` |
| [`ai.advice.read`](ai-hub.md#aiadviceread) | `GET /api/ai/advice/latest` | 単発 | 1000 / - | なし | `browser` |
| [`ai.advice.generate`](ai-hub.md#aiadvicegenerate) | `POST /api/ai/advice/run-now` | チェーン (運び方は未確定) | 1000 / 220000 | あり | `browser` |

### 出席と、帰宅・出発

[presence.md](presence.md)

| 名前 | 口 | 答え方 | `waitMs` / `timeoutMs` | 副作用 | 使う相手 |
|---|---|---|---|---|---|
| [`attendance.event.ingest`](presence.md#attendanceeventingest) | `POST /api/attendance/ingest` | 単発 | 1000 / - | あり | `legatus` |
| [`attendance.event.recent`](presence.md#attendanceeventrecent) | `GET /api/attendance/recent` | 単発 | 1000 / - | なし | - |
| [`presence.home.read`](presence.md#presencehomeread) | `GET /api/home-presence` | 単発 | 1000 / - | なし | `browser` |
| [`presence.home.update`](presence.md#presencehomeupdate) | `PUT /api/home-presence` | 単発 | 1000 / - | あり | `browser` |
| [`presence.rule.test`](presence.md#presenceruletest) | `POST /api/home-presence/rules/{id}/test` | チェーン (運び方は未確定) | 1000 / 160000 | あり | `browser` |

### 判断とルール

[blackbox.md](blackbox.md)

| 名前 | 口 | 答え方 | `waitMs` / `timeoutMs` | 副作用 | 使う相手 |
|---|---|---|---|---|---|
| [`blackbox.decision.list`](blackbox.md#blackboxdecisionlist) | `GET /api/blackbox/decisions` | 単発 | 1000 / - | なし | `browser` |
| [`blackbox.decision.judge`](blackbox.md#blackboxdecisionjudge) | `POST /api/blackbox/decisions/{id}/verdict` | 単発 | 1000 / - | あり | `browser` |
| [`blackbox.rule.list`](blackbox.md#blackboxrulelist) | `GET /api/blackbox/rules` | 単発 | 1000 / - | なし | - |
| [`blackbox.rule.create`](blackbox.md#blackboxrulecreate) | `POST /api/blackbox/rules` | 単発 | 1000 / - | あり | - |
| [`blackbox.rule.update`](blackbox.md#blackboxruleupdate) | `POST /api/blackbox/rules/{id}/toggle` | 単発 | 1000 / - | あり | - |

### ブックマーク

[bookmark.md](bookmark.md)

| 名前 | 口 | 答え方 | `waitMs` / `timeoutMs` | 副作用 | 使う相手 |
|---|---|---|---|---|---|
| [`bookmark.page.save`](bookmark.md#bookmarkpagesave) | `POST /api/bookmark` | 単発 | 1000 / - | あり | `chrome-extension` |
| [`bookmark.url.save`](bookmark.md#bookmarkurlsave) | `POST /api/bookmarks/from-url` | チェーン (運び方は未確定) | 1000 / 35000 | あり | `browser`、`memoria` (Discord の Bot) |
| [`bookmark.item.list`](bookmark.md#bookmarkitemlist) | `GET /api/bookmarks` | 単発 | 1000 / - | なし | `browser`、`memoria-mcp` |
| [`bookmark.item.read`](bookmark.md#bookmarkitemread) | `GET /api/bookmarks/{id}` | 単発 | 1000 / - | なし | `browser`、`memoria-mcp` |
| [`bookmark.item.update`](bookmark.md#bookmarkitemupdate) | `PATCH /api/bookmarks/{id}` | 単発 | 1000 / - | あり | `browser` |
| [`bookmark.item.delete`](bookmark.md#bookmarkitemdelete) | `DELETE /api/bookmarks/{id}` | 単発 | 1000 / - | あり | `browser` |
| [`bookmark.page.read`](bookmark.md#bookmarkpageread) | `GET /api/bookmarks/{id}/html` | 単発 | 1000 / - | なし | `browser`、`memoria-mcp` |
| [`bookmark.access.list`](bookmark.md#bookmarkaccesslist) | `GET /api/bookmarks/{id}/accesses` | 単発 | 1000 / - | なし | `browser` |
| [`bookmark.summary.generate`](bookmark.md#bookmarksummarygenerate) | `POST /api/bookmarks/{id}/resummarize` | チェーン (運び方は未確定) | 1000 / 760000 | あり | `browser` |
| [`bookmark.bundle.export`](bookmark.md#bookmarkbundleexport) | `POST /api/export` | 単発 | 1000 / - | なし | `browser` |
| [`bookmark.bundle.import`](bookmark.md#bookmarkbundleimport) | `POST /api/import` | 単発 | 1000 / - | あり | `browser` |
| [`share.url.save`](bookmark.md#shareurlsave) | `GET /share` | 単発 | 1000 / - | あり | `browser` |

### 本棚

[books.md](books.md)

| 名前 | 口 | 答え方 | `waitMs` / `timeoutMs` | 副作用 | 使う相手 |
|---|---|---|---|---|---|
| [`book.item.list`](books.md#bookitemlist) | `GET /api/books` | 単発 | 1000 / - | なし | `browser` |
| [`book.item.add`](books.md#bookitemadd) | `POST /api/books` | 単発 | 1000 / - | あり | `browser` |
| [`book.item.update`](books.md#bookitemupdate) | `PATCH /api/books/{id}` | 単発 | 1000 / - | あり | `browser` |
| [`book.item.delete`](books.md#bookitemdelete) | `DELETE /api/books/{id}` | 単発 | 1000 / - | あり | `browser` |
| [`book.bibliography.lookup`](books.md#bookbibliographylookup) | `POST /api/books/lookup` | チェーン (運び方は未確定) | 1000 / 245000 | なし | `browser` |
| [`book.bibliography.fill`](books.md#bookbibliographyfill) | `POST /api/books/{id}/enrich` | チェーン (運び方は未確定) | 1000 / 250000 | あり | - |
| [`book.bibliography.backfill`](books.md#bookbibliographybackfill) | `POST /api/books/enrich-missing` | チェーン (運び方は未確定) | 1000 / 1260000 | あり | `browser` |
| [`book.release.list`](books.md#bookreleaselist) | `GET /api/books/new-releases` | 単発 | 1000 / - | なし | `browser` |
| [`book.release.check`](books.md#bookreleasecheck) | `POST /api/books/new-releases/check` | チェーン (運び方は未確定) | 1000 / 910000 | あり | `browser` |
| [`book.release.dismiss`](books.md#bookreleasedismiss) | `POST /api/books/new-releases/{id}/dismiss` | 単発 | 1000 / - | あり | `browser` |
| [`book.suggestion.list`](books.md#booksuggestionlist) | `GET /api/books/suggestions` | 単発 | 1000 / - | なし | `browser` |
| [`book.suggestion.refresh`](books.md#booksuggestionrefresh) | `POST /api/books/suggestions/refresh` | チェーン (運び方は未確定) | 1000 / 600000 | あり | `browser` |
| [`book.suggestion.dismiss`](books.md#booksuggestiondismiss) | `POST /api/books/suggestions/{id}/dismiss` | 単発 | 1000 / - | あり | `browser` |
| [`book.weekly.run`](books.md#bookweeklyrun) | `POST /api/books/run-weekly` | チェーン (運び方は未確定) | 1000 / 1510000 | あり | - |
| [`book.import.state`](books.md#bookimportstate) | `GET /api/books/import/state` | 単発 | 1000 / - | なし | `browser` |
| [`book.import.run`](books.md#bookimportrun) | `POST /api/books/import` | 単発 | 1000 / - | あり | `browser` |
| [`book.config.read`](books.md#bookconfigread) | `GET /api/books/config` | 単発 | 1000 / - | なし | `browser` |
| [`book.config.update`](books.md#bookconfigupdate) | `PUT /api/books/config` | 単発 | 1000 / - | あり | `browser` |

### ブリーフィング

[briefing.md](briefing.md)

| 名前 | 口 | 答え方 | `waitMs` / `timeoutMs` | 副作用 | 使う相手 |
|---|---|---|---|---|---|
| [`briefing.report.preview`](briefing.md#briefingreportpreview) | `GET /api/briefing/preview` | チェーン (運び方は未確定) | 1000 / 35000 | なし | - (人が確かめる) |
| [`briefing.report.send`](briefing.md#briefingreportsend) | `POST /api/briefing/test` | チェーン (運び方は未確定) | 1000 / 160000 | あり | - (人が確かめる) |

### まとめて探す

[clever-search.md](clever-search.md)

| 名前 | 口 | 答え方 | `waitMs` / `timeoutMs` | 副作用 | 使う相手 |
|---|---|---|---|---|---|
| [`search.report.create`](clever-search.md#searchreportcreate) | `POST /api/clever-search` | チェーン (運び方は未確定) | 1000 / 25000 | あり | `browser` |
| [`search.report.list`](clever-search.md#searchreportlist) | `GET /api/clever-search/reports` | 単発 | 1000 / - | なし | `browser` |
| [`search.report.read`](clever-search.md#searchreportread) | `GET /api/clever-search/reports/{id}` | 単発 | 1000 / - | なし | `browser` |

### 開発の量

[dev-throughput.md](dev-throughput.md)

| 名前 | 口 | 答え方 | `waitMs` / `timeoutMs` | 副作用 | 使う相手 |
|---|---|---|---|---|---|
| [`throughput.day.list`](dev-throughput.md#throughputdaylist) | `GET /api/dev-throughput` | 単発 | 1000 / - | なし | `browser` |
| [`throughput.day.collect`](dev-throughput.md#throughputdaycollect) | `POST /api/dev-throughput/sync` | チェーン (運び方は未確定) | 1000 / 3500000 | あり | `browser` |

### 日記と週報

[diary.md](diary.md)

| 名前 | 口 | 答え方 | `waitMs` / `timeoutMs` | 副作用 | 使う相手 |
|---|---|---|---|---|---|
| [`diary.month.list`](diary.md#diarymonthlist) | `GET /api/diary` | 単発 | 1000 / - | なし | `browser`、`genius` |
| [`diary.day.read`](diary.md#diarydayread) | `GET /api/diary/{date}` | 単発 | 1000 / - | なし | `browser`、`genius` |
| [`diary.day.bookmarks`](diary.md#diarydaybookmarks) | `GET /api/diary/{date}/bookmarks` | 単発 | 1000 / - | なし | `browser` |
| [`diary.day.digs`](diary.md#diarydaydigs) | `GET /api/diary/{date}/digs` | 単発 | 1000 / - | なし | `browser` |
| [`diary.day.generate`](diary.md#diarydaygenerate) | `POST /api/diary/{date}/generate` | チェーン (運び方は未確定) | 1000 / 5200000 | あり | `browser` |
| [`diary.day.update`](diary.md#diarydayupdate) | `PATCH /api/diary/{date}` | 単発 | 1000 / - | あり | `browser` |
| [`diary.day.delete`](diary.md#diarydaydelete) | `DELETE /api/diary/{date}` | 単発 | 1000 / - | あり | `browser` |
| [`diary.section.list`](diary.md#diarysectionlist) | `GET /api/diary/{date}/sections` | 単発 | 1000 / - | なし | `browser` |
| [`diary.section.read`](diary.md#diarysectionread) | `GET /api/diary/{date}/sections/{source}` | 単発 | 1000 / - | なし | - |
| [`diary.section.put`](diary.md#diarysectionput) | `PUT /api/diary/{date}/sections/{source}` | 単発 | 1000 / - | あり | `concordia` |
| [`diary.section.delete`](diary.md#diarysectiondelete) | `DELETE /api/diary/{date}/sections/{source}` | 単発 | 1000 / - | あり | `browser` |
| [`diary.settings.read`](diary.md#diarysettingsread) | `GET /api/diary/settings` | 単発 | 1000 / - | なし | `browser` |
| [`diary.settings.update`](diary.md#diarysettingsupdate) | `POST /api/diary/settings` | 単発 | 1000 / - | あり | `browser` |
| [`diary.github.test`](diary.md#diarygithubtest) | `POST /api/diary/test-github` | チェーン (運び方は未確定) | 1000 / 60000 | なし | `browser` |
| [`weekly.month.list`](diary.md#weeklymonthlist) | `GET /api/weekly` | 単発 | 1000 / - | なし | `browser` |
| [`weekly.report.read`](diary.md#weeklyreportread) | `GET /api/weekly/{weekStart}` | 単発 | 1000 / - | なし | `browser` |
| [`weekly.report.generate`](diary.md#weeklyreportgenerate) | `POST /api/weekly/{weekStart}/generate` | チェーン (運び方は未確定) | 1000 / 1720000 | あり | `browser` |
| [`weekly.report.delete`](diary.md#weeklyreportdelete) | `DELETE /api/weekly/{weekStart}` | 単発 | 1000 / - | あり | `browser` |

### 辞書と除外語

[dict.md](dict.md)

| 名前 | 口 | 答え方 | `waitMs` / `timeoutMs` | 副作用 | 使う相手 |
|---|---|---|---|---|---|
| [`dict.entry.list`](dict.md#dictentrylist) | `GET /api/dictionary` | 単発 | 1000 / - | なし | `browser` |
| [`dict.entry.read`](dict.md#dictentryread) | `GET /api/dictionary/{id}` | 単発 | 1000 / - | なし | `browser` |
| [`dict.entry.create`](dict.md#dictentrycreate) | `POST /api/dictionary` | 単発 | 1000 / - | あり | `browser` |
| [`dict.entry.upsert`](dict.md#dictentryupsert) | `POST /api/dictionary/upsert-from-source` | 単発 | 1000 / - | あり | `browser` |
| [`dict.entry.update`](dict.md#dictentryupdate) | `PATCH /api/dictionary/{id}` | 単発 | 1000 / - | あり | `browser` |
| [`dict.entry.delete`](dict.md#dictentrydelete) | `DELETE /api/dictionary/{id}` | 単発 | 1000 / - | あり | `browser` |
| [`dict.link.add`](dict.md#dictlinkadd) | `POST /api/dictionary/{id}/links` | 単発 | 1000 / - | あり | `browser` |
| [`dict.link.remove`](dict.md#dictlinkremove) | `DELETE /api/dictionary/{id}/links` | 単発 | 1000 / - | あり | `browser` |
| [`stopword.list`](dict.md#stopwordlist) | `GET /api/stopwords` | 単発 | 1000 / - | なし | `browser` |
| [`stopword.add`](dict.md#stopwordadd) | `POST /api/stopwords` | 単発 | 1000 / - | あり | `browser` |
| [`stopword.remove`](dict.md#stopwordremove) | `DELETE /api/stopwords/{word}` | 単発 | 1000 / - | あり | `browser` |

### 調査とワードクラウド

[dig.md](dig.md)

| 名前 | 口 | 答え方 | `waitMs` / `timeoutMs` | 副作用 | 使う相手 |
|---|---|---|---|---|---|
| [`dig.session.start`](dig.md#digsessionstart) | `POST /api/dig` | チェーン (運び方は未確定) | 1000 / 2500000 | あり | `browser` |
| [`dig.session.list`](dig.md#digsessionlist) | `GET /api/dig` | 単発 | 1000 / - | なし | `browser` |
| [`dig.session.read`](dig.md#digsessionread) | `GET /api/dig/{id}` | 単発 | 1000 / - | なし | `browser` |
| [`dig.session.delete`](dig.md#digsessiondelete) | `DELETE /api/dig/{id}` | 単発 | 1000 / - | あり | `browser` |
| [`dig.review.list`](dig.md#digreviewlist) | `GET /api/dig/by-review` | 単発 | 1000 / - | なし | - |
| [`dig.engine.list`](dig.md#digenginelist) | `GET /api/dig/engines` | 単発 | 1000 / - | なし | `browser` |
| [`dig.theme.list`](dig.md#digthemelist) | `GET /api/dig/themes` | 単発 | 1000 / - | なし | `browser` |
| [`dig.sources.save`](dig.md#digsourcessave) | `POST /api/dig/{id}/save` | チェーン (運び方は未確定) | 1000 / 770000 | あり | `browser` |
| [`wordcloud.create`](dig.md#wordcloudcreate) | `POST /api/wordcloud` | チェーン (運び方は未確定) | 1000 / 1250000 | あり | `browser` |
| [`wordcloud.bookmark.create`](dig.md#wordcloudbookmarkcreate) | `POST /api/bookmarks/{id}/wordcloud` | チェーン (運び方は未確定) | 1000 / 1250000 | あり | `browser` |
| [`wordcloud.bookmark.read`](dig.md#wordcloudbookmarkread) | `GET /api/bookmarks/{id}/wordcloud` | 単発 | 1000 / - | なし | - |
| [`wordcloud.list`](dig.md#wordcloudlist) | `GET /api/wordcloud` | 単発 | 1000 / - | なし | - |
| [`wordcloud.read`](dig.md#wordcloudread) | `GET /api/wordcloud/{id}` | 単発 | 1000 / - | なし | `browser` |
| [`wordcloud.graph`](dig.md#wordcloudgraph) | `GET /api/wordcloud/{id}/graph` | 単発 | 1000 / - | なし | `browser` |
| [`wordcloud.siblings`](dig.md#wordcloudsiblings) | `GET /api/wordcloud/{id}/siblings` | 単発 | 1000 / - | なし | `browser` |
| [`wordcloud.merge`](dig.md#wordcloudmerge) | `POST /api/wordcloud/merge` | 単発 | 1000 / - | あり | `browser` |
| [`wordcloud.word.check`](dig.md#wordcloudwordcheck) | `POST /api/wordcloud/validate-word` | チェーン (運び方は未確定) | 1000 / 65000 | なし | `browser` |

### Discord

[discord.md](discord.md)

| 名前 | 口 | 答え方 | `waitMs` / `timeoutMs` | 副作用 | 使う相手 |
|---|---|---|---|---|---|
| [`discord.config.read`](discord.md#discordconfigread) | `GET /api/discord/config` | 単発 | 1000 / - | なし | `browser` |
| [`discord.config.update`](discord.md#discordconfigupdate) | `PATCH /api/discord/config` | 単発 | 1000 / - | あり | `browser` |
| [`discord.message.announce`](discord.md#discordmessageannounce) | `POST /api/discord/announce` | チェーン (運び方は未確定) | 1000 / 125000 | あり | - |
| [`discord.recommendation.post`](discord.md#discordrecommendationpost) | `POST /api/discord/recommend/post-now` | チェーン (運び方は未確定) | 1000 / 6200000 | あり | - |

### ドメインの辞書

[domain.md](domain.md)

| 名前 | 口 | 答え方 | `waitMs` / `timeoutMs` | 副作用 | 使う相手 |
|---|---|---|---|---|---|
| [`domain.list`](domain.md#domainlist) | `GET /api/domains` | 単発 | 1000 / - | なし | `browser` |
| [`domain.read`](domain.md#domainread) | `GET /api/domains/{domain}` | 単発 | 1000 / - | なし | - |
| [`domain.add`](domain.md#domainadd) | `POST /api/domains/from-url` | チェーン (運び方は未確定) | 1000 / 620000 | あり | `browser` |
| [`domain.classify`](domain.md#domainclassify) | `POST /api/domains/{domain}/regenerate` | チェーン (運び方は未確定) | 1000 / 620000 | あり | `browser` |
| [`domain.visited.classify`](domain.md#domainvisitedclassify) | `POST /api/domains/recatalog-all` | チェーン (運び方は未確定) | 1000 / 7600000 | あり | `browser` |
| [`domain.update`](domain.md#domainupdate) | `PATCH /api/domains/{domain}` | 単発 | 1000 / - | あり | `browser` |
| [`domain.delete`](domain.md#domaindelete) | `DELETE /api/domains/{domain}` | 単発 | 1000 / - | あり | `browser` |

### 拡張の決まり、AI との会話、届いた数

[extension.md](extension.md)

| 名前 | 口 | 答え方 | `waitMs` / `timeoutMs` | 副作用 | 使う相手 |
|---|---|---|---|---|---|
| [`extension.rule.read`](extension.md#extensionruleread) | `GET /api/extension/rules` | 単発 | 1000 / - | あり (初回だけ) | `chrome-extension` |
| [`extension.rule.update`](extension.md#extensionruleupdate) | `PUT /api/extension/rules` | 単発 | 1000 / - | あり | `chrome-extension` |
| [`extension.status.read`](extension.md#extensionstatusread) | `GET /api/extension/status` | 単発 | 1000 / - | なし | `browser` |
| [`chat.message.add`](extension.md#chatmessageadd) | `POST /api/external-chat/messages` | 単発 | 1000 / - | あり | `browser`、`memoria-mcp` |
| [`chat.message.list`](extension.md#chatmessagelist) | `GET /api/external-chat/messages` | 単発 | 1000 / - | なし | `browser` |
| [`source.stats.read`](extension.md#sourcestatsread) | `GET /api/external/stats` | 単発 | 1000 / - | なし | `browser` |

### 目標の記録

[goal.md](goal.md)

| 名前 | 口 | 答え方 | `waitMs` / `timeoutMs` | 副作用 | 使う相手 |
|---|---|---|---|---|---|
| [`goal.evaluation.list`](goal.md#goalevaluationlist) | `GET /api/goal-evals` | チェーン (運び方は未確定) | 1000 / 20000 | なし | `browser` |

### 実装のメモ

[impl.md](impl.md)

| 名前 | 口 | 答え方 | `waitMs` / `timeoutMs` | 副作用 | 使う相手 |
|---|---|---|---|---|---|
| [`impl.note.list`](impl.md#implnotelist) | `GET /api/implementation-notes` | 単発 | 1000 / - | なし | - |
| [`impl.note.create`](impl.md#implnotecreate) | `POST /api/implementation-notes` | 単発 | 1000 / - | あり | `memoria-mcp` |
| [`impl.note.update`](impl.md#implnoteupdate) | `PATCH /api/implementation-notes/{id}` | 単発 | 1000 / - | あり | - |
| [`impl.note.delete`](impl.md#implnotedelete) | `DELETE /api/implementation-notes/{id}` | 単発 | 1000 / - | あり | - |

### LINE

[line.md](line.md)

| 名前 | 口 | 答え方 | `waitMs` / `timeoutMs` | 副作用 | 使う相手 |
|---|---|---|---|---|---|
| [`line.settings.read`](line.md#linesettingsread) | `GET /api/line/settings` | 単発 | 1000 / - | なし | `browser` |
| [`line.settings.update`](line.md#linesettingsupdate) | `PUT /api/line/settings` | 単発 | 1000 / - | あり | `browser` |
| [`line.test.send`](line.md#linetestsend) | `POST /api/line/test` | チェーン (運び方は未確定) | 1000 / 12000 | あり | `browser` |
| [`line.webhook.receive`](line.md#linewebhookreceive) | `POST /api/integrations/line/webhook` | チェーン (運び方は未確定) | 1000 / 620000 | あり | `concordia` |
| [`line.relay.read`](line.md#linerelayread) | `GET /api/line/relay` | 単発 | 1000 / - | なし | `browser` |
| [`line.relay.token.issue`](line.md#linerelaytokenissue) | `POST /api/line/relay/token` | 単発 | 1000 / - | あり | `browser` |
| [`line.relay.token.delete`](line.md#linerelaytokendelete) | `DELETE /api/line/relay/token` | 単発 | 1000 / - | あり | `browser` |
| [`line.relay.code.issue`](line.md#linerelaycodeissue) | `POST /api/line/relay/link-code` | 単発 | 1000 / - | あり | `browser` |

### LLM の使用量

[llm-usage.md](llm-usage.md)

| 名前 | 口 | 答え方 | `waitMs` / `timeoutMs` | 副作用 | 使う相手 |
|---|---|---|---|---|---|
| [`llm.usage.read`](llm-usage.md#llmusageread) | `GET /api/llm-usage` | 単発 | 1000 / - | なし | `browser` |
| [`llm.usage.remaining.read`](llm-usage.md#llmusageremainingread) | `GET /api/llm-usage/remaining` | チェーン (運び方は未確定) | 1000 / 10000 | なし | `browser` |
| [`llm.usage.sync.read`](llm-usage.md#llmusagesyncread) | `GET /api/llm-usage/sync` | 単発 | 1000 / - | なし | - |
| [`llm.usage.sync.start`](llm-usage.md#llmusagesyncstart) | `POST /api/llm-usage/sync` | チェーン (運び方は未確定) | 1000 / 3600000 | あり | `browser` |

### 閲覧と位置

[visit.md](visit.md)

| 名前 | 口 | 答え方 | `waitMs` / `timeoutMs` | 副作用 | 使う相手 |
|---|---|---|---|---|---|
| [`access.record`](visit.md#accessrecord) | `POST /api/access` | 単発 | 1000 / - | あり | `chrome-extension` |
| [`visit.unsaved.list`](visit.md#visitunsavedlist) | `GET /api/visits/unsaved` | 単発 | 1000 / - | あり | - |
| [`visit.unsaved.count`](visit.md#visitunsavedcount) | `GET /api/visits/unsaved/count` | 単発 | 1000 / - | なし | - |
| [`visit.suggested.list`](visit.md#visitsuggestedlist) | `GET /api/visits/suggested` | 単発 | 1000 / - | なし | `memoria-mcp` |
| [`visit.delete`](visit.md#visitdelete) | `DELETE /api/visits` | 単発 | 1000 / - | あり | - |
| [`visit.bookmark`](visit.md#visitbookmark) | `POST /api/visits/bookmark` | チェーン (運び方は未確定) | 1000 / 770000 | あり | `browser`、`memoria-mcp` |
| [`worklog.browsing.read`](visit.md#worklogbrowsingread) | `GET /api/worklog/browsing` | 単発 | 1000 / - | なし | `browser`、`genius` |
| [`worklog.server.read`](visit.md#worklogserverread) | `GET /api/worklog/server-events` | 単発 | 1000 / - | なし | `browser`、`genius` |
| [`location.ingest`](visit.md#locationingest) | `POST /api/locations/ingest` | 単発 | 1000 / - | あり | `owntracks` |
| [`location.list`](visit.md#locationlist) | `GET /api/locations` | 単発 | 1000 / - | なし | `browser`、`genius` |
| [`location.recent.list`](visit.md#locationrecentlist) | `GET /api/locations/recent` | 単発 | 1000 / - | なし | `browser` |
| [`location.latest.read`](visit.md#locationlatestread) | `GET /api/locations/latest` | 単発 | 1000 / - | なし | `browser` |
| [`location.day.list`](visit.md#locationdaylist) | `GET /api/locations/days` | 単発 | 1000 / - | なし | `browser`、`genius` |
| [`location.delete`](visit.md#locationdelete) | `DELETE /api/locations` | 単発 | 1000 / - | あり | - |
| [`location.place.resolve`](visit.md#locationplaceresolve) | `POST /api/locations/resolve-all` | チェーン (運び方は未確定) | 1000 / 5600000 | あり | - |
| [`location.place.errors`](visit.md#locationplaceerrors) | `GET /api/locations/resolve-debug` | 単発 | 1000 / - | なし | - |
| [`location.compress`](visit.md#locationcompress) | `POST /api/locations/compress` | 単発 | 1000 / - | あり | - |
| [`location.key.read`](visit.md#locationkeyread) | `GET /api/locations/settings` | 単発 | 1000 / - | なし | `browser` |
| [`location.key.issue`](visit.md#locationkeyissue) | `POST /api/locations/settings/regenerate` | 単発 | 1000 / - | あり | `browser` |
| [`location.key.delete`](visit.md#locationkeydelete) | `DELETE /api/locations/settings/key` | 単発 | 1000 / - | あり | `browser` |
| [`location.live.subscribe`](visit.md#locationlivesubscribe) | `WebSocket /ws/locations` | 単発 | 1000 / - | なし | `browser` |

### 食事

[meal.md](meal.md)

| 名前 | 口 | 答え方 | `waitMs` / `timeoutMs` | 副作用 | 使う相手 |
|---|---|---|---|---|---|
| [`meal.photo.create`](meal.md#mealphotocreate) | `POST /api/meals` | チェーン (運び方は未確定) | 1000 / 730000 | あり | `browser`、`memoria` (Discord の Bot) |
| [`meal.manual.create`](meal.md#mealmanualcreate) | `POST /api/meals/manual` | チェーン (運び方は未確定) | 1000 / 490000 | あり | `browser`、`memoria` (Discord の Bot) |
| [`meal.list`](meal.md#meallist) | `GET /api/meals` | 単発 | 1000 / - | なし | `browser`、`memoria` (Discord の Bot)、`genius` |
| [`meal.read`](meal.md#mealread) | `GET /api/meals/{id}` | 単発 | 1000 / - | なし | `browser` |
| [`meal.photo.read`](meal.md#mealphotoread) | `GET /api/meals/{id}/photo` | 単発 | 1000 / - | なし | `browser` |
| [`meal.edit`](meal.md#mealedit) | `PATCH /api/meals/{id}` | チェーン (運び方は未確定) | 1000 / 490000 | あり | `browser` |
| [`meal.delete`](meal.md#mealdelete) | `DELETE /api/meals/{id}` | 単発 | 1000 / - | あり | `browser` |
| [`meal.photo.reanalyze`](meal.md#mealphotoreanalyze) | `POST /api/meals/{id}/reanalyze` | チェーン (運び方は未確定) | 1000 / 730000 | あり | `browser` |
| [`meal.addition.create`](meal.md#mealadditioncreate) | `POST /api/meals/{id}/additions` | チェーン (運び方は未確定) | 1000 / 490000 | あり | `browser` |
| [`meal.addition.edit`](meal.md#mealadditionedit) | `PATCH /api/meals/{id}/additions/{idx}` | 単発 | 1000 / - | あり | `browser` |
| [`meal.addition.delete`](meal.md#mealadditiondelete) | `DELETE /api/meals/{id}/additions/{idx}` | 単発 | 1000 / - | あり | `browser` |

### ノートへの取り込み

[note.md](note.md)

| 名前 | 口 | 答え方 | `waitMs` / `timeoutMs` | 副作用 | 使う相手 |
|---|---|---|---|---|---|
| [`note.import.chat`](note.md#noteimportchat) | `POST /api/notes/from-chat` | 単発 | 10000 / - | あり | `chrome-extension` |
| [`note.import.notion`](note.md#noteimportnotion) | `POST /api/notes/from-notion` | 単発 | 10000 / - | あり | `chrome-extension` |
| [`note.import.text`](note.md#noteimporttext) | `POST /api/notes/from-text` | 単発 | 10000 / - | あり | `concordia` (日ごとの目標。15 秒で諦める) |
| [`note.import.reparse`](note.md#noteimportreparse) | `POST /api/bookmarks/{id}/reparse` | 単発 | 10000 / - | あり | - |
| [`note.moved`](note.md#notemoved) | `GET /api/notes/{path:*}`、`POST /api/notes/{path:*}`、`PUT /api/notes/{path:*}`、`PATCH /api/notes/{path:*}`、`DELETE /api/notes/{path:*}` | 単発 | 1000 / - | なし | - |

### Tabula

[tabula.md](tabula.md)

| 名前 | 口 | 答え方 | `waitMs` / `timeoutMs` | 副作用 | 使う相手 |
|---|---|---|---|---|---|
| [`tabula.place.read`](tabula.md#tabulaplaceread) | `GET /api/tabula` | 単発 | 1000 / - | なし | `browser` |
| [`tabula.page.list`](tabula.md#tabulapagelist) | `GET /api/tabula/pages` | 単発 | 10000 / - | なし | `browser` |
| [`tabula.page.read`](tabula.md#tabulapageread) | `GET /api/tabula/pages/{id}` | 単発 | 10000 / - | なし | `browser` |
| [`tabula.open`](tabula.md#tabulaopen) | `GET /tabula` | 単発 | 1000 / - | なし | `browser` |
| [`tabula.relay.read`](tabula.md#tabularelayread) | `GET /tabula/{path:*}` | 単発 | 10000 / - | なし | `browser` |
| [`tabula.relay.write`](tabula.md#tabularelaywrite) | `POST /tabula/{path:*}`、`PUT /tabula/{path:*}`、`DELETE /tabula/{path:*}`、`PATCH /tabula/{path:*}` | 単発 | 10000 / - | あり | `browser` |

### ほかのサービスからの通知

[notifications.md](notifications.md)

| 名前 | 口 | 答え方 | `waitMs` / `timeoutMs` | 副作用 | 使う相手 |
|---|---|---|---|---|---|
| [`notification.send`](notifications.md#notificationsend) | `POST /api/notifications` | チェーン (運び方は未確定) | 1000 / 90000 | あり | `actio` (`cpp/areas/team/` の通知の送り出し) |

### 端末への通知

[push.md](push.md)

| 名前 | 口 | 答え方 | `waitMs` / `timeoutMs` | 副作用 | 使う相手 |
|---|---|---|---|---|---|
| [`push.key.read`](push.md#pushkeyread) | `GET /api/push/vapid-public-key` | 単発 | 1000 / - | なし | `browser` |
| [`push.subscription.save`](push.md#pushsubscriptionsave) | `POST /api/push/subscribe` | 単発 | 1000 / - | あり | `browser` |
| [`push.subscription.list`](push.md#pushsubscriptionlist) | `GET /api/push/subscriptions` | 単発 | 1000 / - | なし | `browser` |
| [`push.subscription.delete`](push.md#pushsubscriptiondelete) | `DELETE /api/push/subscriptions/{id}` | 単発 | 1000 / - | あり | `browser` |
| [`push.test`](push.md#pushtest) | `POST /api/push/test` | チェーン (運び方は未確定) | 1000 / 90000 | あり | `browser` |

### 設定

[config.md](config.md)

| 名前 | 口 | 答え方 | `waitMs` / `timeoutMs` | 副作用 | 使う相手 |
|---|---|---|---|---|---|
| [`config.privacy.read`](config.md#configprivacyread) | `GET /api/privacy/settings` | 単発 | 1000 / - | なし | `browser` |
| [`config.privacy.edit`](config.md#configprivacyedit) | `PATCH /api/privacy/settings` | 単発 | 1000 / - | あり | `browser` |
| [`config.llm.read`](config.md#configllmread) | `GET /api/llm/config` | 単発 | 1000 / - | なし | `browser` |
| [`config.llm.edit`](config.md#configllmedit) | `PATCH /api/llm/config` | 単発 | 1000 / - | あり | `browser` |
| [`config.maps.read`](config.md#configmapsread) | `GET /api/maps/config` | 単発 | 1000 / - | なし | `browser` |
| [`config.maps.edit`](config.md#configmapsedit) | `PATCH /api/maps/config` | 単発 | 1000 / - | あり | `browser` |
| [`config.maps.find`](config.md#configmapsfind) | `POST /api/maps/config/auto-fetch` | チェーン (運び方は未確定) | 1000 / 310000 | あり | `browser` |
| [`config.tracks.read`](config.md#configtracksread) | `GET /api/tracks/settings` | 単発 | 1000 / - | なし | `browser` |
| [`config.tracks.edit`](config.md#configtracksedit) | `PATCH /api/tracks/settings` | 単発 | 1000 / - | あり | `browser` |
| [`config.setup-doc.list`](config.md#configsetup-doclist) | `GET /api/setup-docs` | 単発 | 1000 / - | なし | `browser` |
| [`config.setup-doc.read`](config.md#configsetup-docread) | `GET /api/setup-docs/{key}` | 単発 | 1000 / - | なし | `browser` |
| [`config.server.read`](config.md#configserverread) | `GET /api/server/info` | 単発 | 1000 / - | なし | `browser`、`corpus` (`/.well-known/corpus-service.json` が、生死の確認の先として指している) |
| [`config.tutorial.read`](config.md#configtutorialread) | `GET /api/tutorial/status` | 単発 | 1000 / - | なし | - |
| [`config.tutorial.complete`](config.md#configtutorialcomplete) | `POST /api/tutorial/complete` | 単発 | 1000 / - | あり | `browser` |
| [`config.tutorial.reset`](config.md#configtutorialreset) | `POST /api/tutorial/reset` | 単発 | 1000 / - | あり | `browser` |

### 通信の記録

[packet-monitor.md](packet-monitor.md)

| 名前 | 口 | 答え方 | `waitMs` / `timeoutMs` | 副作用 | 使う相手 |
|---|---|---|---|---|---|
| [`packet.summary.read`](packet-monitor.md#packetsummaryread) | `GET /api/packet-monitor/summary` | チェーン (運び方は未確定) | 1000 / 100000 | なし | `browser` |
| [`packet.service.list`](packet-monitor.md#packetservicelist) | `GET /api/packet-monitor/well-known` | 単発 | 1000 / - | なし | `browser` |
| [`packet.process.list`](packet-monitor.md#packetprocesslist) | `GET /api/packet-monitor/processes` | 単発 | 10000 / - | なし | `browser` |
| [`packet.registered.list`](packet-monitor.md#packetregisteredlist) | `GET /api/packet-monitor/registered` | 単発 | 1000 / - | なし | `browser` |
| [`packet.registered.add`](packet-monitor.md#packetregisteredadd) | `POST /api/packet-monitor/registered` | 単発 | 1000 / - | あり | `browser` |
| [`packet.registered.remove`](packet-monitor.md#packetregisteredremove) | `DELETE /api/packet-monitor/registered/{key}` | 単発 | 1000 / - | あり | `browser` |
| [`packet.name.lookup`](packet-monitor.md#packetnamelookup) | `POST /api/packet-monitor/lookup-ptr` | 単発 | 5000 / - | なし | - |
| [`packet.endpoint.identify`](packet-monitor.md#packetendpointidentify) | `POST /api/packet-monitor/identify-with-ai` | チェーン (運び方は未確定) | 1000 / 100000 | なし | `browser` |
| [`packet.process.identify`](packet-monitor.md#packetprocessidentify) | `POST /api/packet-monitor/identify-process` | チェーン (運び方は未確定) | 1000 / 100000 | なし | `browser` |
| [`packet.capture.inspect`](packet-monitor.md#packetcaptureinspect) | `POST /api/packet-monitor/inspect` | チェーン (運び方は未確定) | 1000 / 20000 | あり | `browser` |

### 性格の傾向の共有

[personality.md](personality.md)

| 名前 | 口 | 答え方 | `waitMs` / `timeoutMs` | 副作用 | 使う相手 |
|---|---|---|---|---|---|
| [`personality.status.read`](personality.md#personalitystatusread) | `GET /api/personality-export/status` | 単発 | 1000 / - | なし | `browser` |
| [`personality.settings.edit`](personality.md#personalitysettingsedit) | `PATCH /api/personality-export/settings` | 単発 | 1000 / - | あり | `browser` |
| [`personality.token.issue`](personality.md#personalitytokenissue) | `POST /api/personality-export/token` | 単発 | 1000 / - | あり | `browser` |
| [`personality.token.revoke`](personality.md#personalitytokenrevoke) | `DELETE /api/personality-export/token` | 単発 | 1000 / - | あり | `browser` |
| [`personality.features.read`](personality.md#personalityfeaturesread) | `GET /api/external/personality-features` | 単発 | 5000 / - | なし | `volputas` (`player-profile-server` の `memoriaService.js`) |

### ユーザーのアプリ

[plugin.md](plugin.md)

| 名前 | 口 | 答え方 | `waitMs` / `timeoutMs` | 副作用 | 使う相手 |
|---|---|---|---|---|---|
| [`plugin.list`](plugin.md#pluginlist) | `GET /api/plugins` | 単発 | 1000 / - | なし | `browser` |
| [`plugin.reload`](plugin.md#pluginreload) | `POST /api/plugins/{id}/reload` | 単発 | 1000 / - | なし | `browser` |
| [`plugin.trend.read`](plugin.md#plugintrendread) | `GET /api/plugins/{id}/trends` | 単発 | 1000 / - | なし | `browser` |
| [`plugin.catalog.read`](plugin.md#plugincatalogread) | `GET /api/plugin-packages/catalog` | 単発 | 1000 / - | なし | - |

### ふるさと納税

[furusato.md](furusato.md)

| 名前 | 口 | 答え方 | `waitMs` / `timeoutMs` | 副作用 | 使う相手 |
|---|---|---|---|---|---|
| [`furusato.page.open`](furusato.md#furusatopageopen) | `GET /plugins/furusato-nozei`、`GET /plugins/furusato-nozei/` | 単発 | 1000 / - | なし | `browser` |
| [`furusato.settings.read`](furusato.md#furusatosettingsread) | `GET /plugins/furusato-nozei/api/settings` | 単発 | 1000 / - | なし | `browser` |
| [`furusato.settings.save`](furusato.md#furusatosettingssave) | `POST /plugins/furusato-nozei/api/settings` | 単発 | 1000 / - | あり | `browser` |
| [`furusato.limit.simulate`](furusato.md#furusatolimitsimulate) | `POST /plugins/furusato-nozei/api/simulate` | 単発 | 1000 / - | なし | `browser` |
| [`furusato.summary.read`](furusato.md#furusatosummaryread) | `GET /plugins/furusato-nozei/api/summary` | 単発 | 1000 / - | なし | `browser` |
| [`furusato.suggestion.make`](furusato.md#furusatosuggestionmake) | `POST /plugins/furusato-nozei/api/suggest` | チェーン (運び方は未確定) | 1000 / 190000 | あり | `browser` |
| [`furusato.suggestion.latest`](furusato.md#furusatosuggestionlatest) | `GET /plugins/furusato-nozei/api/suggestions/latest` | 単発 | 1000 / - | なし | `browser` |
| [`furusato.gift.list`](furusato.md#furusatogiftlist) | `GET /plugins/furusato-nozei/api/gifts` | 単発 | 1000 / - | なし | `browser` |
| [`furusato.gift.create`](furusato.md#furusatogiftcreate) | `POST /plugins/furusato-nozei/api/gifts` | 単発 | 1000 / - | あり | `browser` |
| [`furusato.gift.read`](furusato.md#furusatogiftread) | `GET /plugins/furusato-nozei/api/gifts/{id}` | 単発 | 1000 / - | なし | - |
| [`furusato.gift.edit`](furusato.md#furusatogiftedit) | `PATCH /plugins/furusato-nozei/api/gifts/{id}` | 単発 | 1000 / - | あり | `browser` |
| [`furusato.gift.delete`](furusato.md#furusatogiftdelete) | `DELETE /plugins/furusato-nozei/api/gifts/{id}` | 単発 | 1000 / - | あり | `browser` |
| [`furusato.bookmark.list`](furusato.md#furusatobookmarklist) | `GET /plugins/furusato-nozei/api/bookmarks` | 単発 | 1000 / - | なし | `browser` |
| [`furusato.bookmark.create`](furusato.md#furusatobookmarkcreate) | `POST /plugins/furusato-nozei/api/bookmarks` | 単発 | 1000 / - | あり | `chrome-extension` (Chrome 拡張の「ふるさと納税」) |
| [`furusato.bookmark.edit`](furusato.md#furusatobookmarkedit) | `PATCH /plugins/furusato-nozei/api/bookmarks/{id}` | 単発 | 1000 / - | あり | `browser` |
| [`furusato.bookmark.delete`](furusato.md#furusatobookmarkdelete) | `DELETE /plugins/furusato-nozei/api/bookmarks/{id}` | 単発 | 1000 / - | あり | `browser` |

### 傾向、おすすめ、稼働、列

[misc.md](misc.md)

| 名前 | 口 | 答え方 | `waitMs` / `timeoutMs` | 副作用 | 使う相手 |
|---|---|---|---|---|---|
| [`category.list`](misc.md#categorylist) | `GET /api/categories` | 単発 | 1000 / - | なし | `browser`、`memoria-mcp` |
| [`trend.category.read`](misc.md#trendcategoryread) | `GET /api/trends/categories` | 単発 | 1000 / - | なし | `browser` |
| [`trend.category.compare`](misc.md#trendcategorycompare) | `GET /api/trends/category-diff` | 単発 | 1000 / - | なし | `browser` |
| [`trend.timeline.read`](misc.md#trendtimelineread) | `GET /api/trends/timeline` | 単発 | 1000 / - | なし | `browser` |
| [`trend.domain.read`](misc.md#trenddomainread) | `GET /api/trends/domains` | 単発 | 1000 / - | なし | `browser` |
| [`trend.visit.read`](misc.md#trendvisitread) | `GET /api/trends/visit-domains` | 単発 | 1000 / - | なし | `browser` |
| [`trend.work.read`](misc.md#trendworkread) | `GET /api/trends/work-hours` | 単発 | 1000 / - | なし | `browser`、`genius` |
| [`trend.keyword.read`](misc.md#trendkeywordread) | `GET /api/trends/keywords` | 単発 | 1000 / - | なし | `browser` |
| [`trend.walking.read`](misc.md#trendwalkingread) | `GET /api/trends/gps-walking` | 単発 | 1000 / - | なし | `browser`、`genius` |
| [`trend.github.read`](misc.md#trendgithubread) | `GET /api/trends/github` | チェーン (運び方は未確定) | 1000 / 90000 | なし | `browser` |
| [`recommendation.read`](misc.md#recommendationread) | `GET /api/recommendations` | 単発 | 1000 / - | なし | `browser` |
| [`recommendation.refuse`](misc.md#recommendationrefuse) | `POST /api/recommendations/not-useful` | 単発 | 1000 / - | あり | `browser` |
| [`recommendation.run`](misc.md#recommendationrun) | `POST /api/recommendations/run` | チェーン (運び方は未確定) | 1000 / 6060000 | あり | `browser` |
| [`recommendation.cancel`](misc.md#recommendationcancel) | `POST /api/recommendations/cancel` | 単発 | 1000 / - | あり | - |
| [`recommendation.run.list`](misc.md#recommendationrunlist) | `GET /api/recommendations/runs` | 単発 | 1000 / - | なし | - |
| [`recommendation.run.read`](misc.md#recommendationrunread) | `GET /api/recommendations/runs/{id}` | 単発 | 1000 / - | なし | - |
| [`uptime.event.list`](misc.md#uptimeeventlist) | `GET /api/events` | 単発 | 1000 / - | なし | - |
| [`uptime.read`](misc.md#uptimeread) | `GET /api/uptime` | 単発 | 1000 / - | なし | `browser` |
| [`staleness.read`](misc.md#stalenessread) | `GET /api/staleness` | 単発 | 1000 / - | なし | - |
| [`queue.depth.read`](misc.md#queuedepthread) | `GET /api/queue` | 単発 | 1000 / - | なし | `desktop` (デスクトップの常駐) |
| [`queue.item.list`](misc.md#queueitemlist) | `GET /api/queue/items` | 単発 | 1000 / - | なし | `browser` |
| [`rail.status.read`](misc.md#railstatusread) | `GET /api/rail-status/kanto` | 単発 | 1000 / - | なし | - |
| [`goal.public.list`](misc.md#goalpubliclist) | `GET /api/public-goals` | 単発 | 1000 / - | なし | `browser` |
| [`roadmap.read`](misc.md#roadmapread) | `GET /api/roadmaps` | 単発 | 1000 / - | なし | `browser` |
| [`tendentia.summary.read`](misc.md#tendentiasummaryread) | `GET /api/tendentia/summary` | 単発 | 10000 / - | なし | `browser` |

### RSS

[rss.md](rss.md)

| 名前 | 口 | 答え方 | `waitMs` / `timeoutMs` | 副作用 | 使う相手 |
|---|---|---|---|---|---|
| [`rss.preset.list`](rss.md#rsspresetlist) | `GET /api/rss/presets` | 単発 | 1000 / - | なし | `browser` |
| [`rss.feed.discover`](rss.md#rssfeeddiscover) | `POST /api/rss/discover` | 単発 | 10000 / - | なし | `browser` |
| [`rss.feed.list`](rss.md#rssfeedlist) | `GET /api/rss/feeds` | 単発 | 1000 / - | なし | `browser` |
| [`rss.feed.create`](rss.md#rssfeedcreate) | `POST /api/rss/feeds` | チェーン (運び方は未確定) | 1000 / 340000 | あり | `browser` |
| [`rss.feed.edit`](rss.md#rssfeededit) | `PATCH /api/rss/feeds/{id}` | 単発 | 1000 / - | あり | `browser` |
| [`rss.feed.delete`](rss.md#rssfeeddelete) | `DELETE /api/rss/feeds/{id}` | 単発 | 1000 / - | あり | `browser` |
| [`rss.feed.refresh`](rss.md#rssfeedrefresh) | `POST /api/rss/feeds/{id}/refresh` | チェーン (運び方は未確定) | 1000 / 340000 | あり | `browser` |
| [`rss.round.run`](rss.md#rssroundrun) | `POST /api/rss/refresh` | チェーン (運び方は未確定) | 1000 / 1000000 | あり | `browser` |
| [`rss.settings.read`](rss.md#rsssettingsread) | `GET /api/rss/settings` | 単発 | 1000 / - | なし | `browser` |
| [`rss.settings.edit`](rss.md#rsssettingsedit) | `PATCH /api/rss/settings` | 単発 | 1000 / - | あり | `browser` |
| [`rss.article.list`](rss.md#rssarticlelist) | `GET /api/rss/articles` | 単発 | 1000 / - | なし | `browser` |
| [`rss.article.mark-read`](rss.md#rssarticlemark-read) | `POST /api/rss/articles/{id}/read` | 単発 | 1000 / - | あり | `browser` |
| [`rss.article.star`](rss.md#rssarticlestar) | `POST /api/rss/articles/{id}/star` | 単発 | 1000 / - | あり | `browser` |
| [`rss.article.score`](rss.md#rssarticlescore) | `POST /api/rss/articles/{id}/score` | チェーン (運び方は未確定) | 1000 / 35000 | あり | - |
| [`rss.article.summarize`](rss.md#rssarticlesummarize) | `POST /api/rss/articles/{id}/summarize` | チェーン (運び方は未確定) | 1000 / 60000 | あり | `browser` |
| [`rss.digest.read`](rss.md#rssdigestread) | `GET /api/rss/digest` | 単発 | 1000 / - | なし | `browser`、`concordia` (画面の部品。4 秒で諦める) |
| [`rss.digest.make`](rss.md#rssdigestmake) | `POST /api/rss/digest` | チェーン (運び方は未確定) | 1000 / 95000 | あり | `browser` |
| [`rss.discord.post`](rss.md#rssdiscordpost) | `POST /api/rss/discord-post` | チェーン (運び方は未確定) | 1000 / 130000 | あり | `browser` |
| [`rss.interest.list`](rss.md#rssinterestlist) | `GET /api/rss/interests` | 単発 | 1000 / - | なし | `browser` |
| [`rss.interest.create`](rss.md#rssinterestcreate) | `POST /api/rss/interests` | 単発 | 1000 / - | あり | `browser` |
| [`rss.interest.edit`](rss.md#rssinterestedit) | `PATCH /api/rss/interests/{id}` | 単発 | 1000 / - | あり | `browser` |
| [`rss.interest.delete`](rss.md#rssinterestdelete) | `DELETE /api/rss/interests/{id}` | 単発 | 1000 / - | あり | `browser` |
| [`rss.rescore`](rss.md#rssrescore) | `POST /api/rss/rescore` | チェーン (運び方は未確定) | 1000 / 1560000 | あり | `browser` |

### 更新の見張り

[release-watch.md](release-watch.md)

| 名前 | 口 | 答え方 | `waitMs` / `timeoutMs` | 副作用 | 使う相手 |
|---|---|---|---|---|---|
| [`release.config.read`](release-watch.md#releaseconfigread) | `GET /api/release-watch/config` | 単発 | 1000 / - | なし | `browser` |
| [`release.config.replace`](release-watch.md#releaseconfigreplace) | `PUT /api/release-watch/config` | 単発 | 1000 / - | あり | `browser` |
| [`release.digest.read`](release-watch.md#releasedigestread) | `GET /api/release-watch/digest` | 単発 | 1000 / - | なし | `browser` |
| [`release.refresh`](release-watch.md#releaserefresh) | `POST /api/release-watch/refresh` | チェーン (運び方は未確定) | 1000 / 7200000 | あり | `browser` |

### 見ているリポ

[repo.md](repo.md)

| 名前 | 口 | 答え方 | `waitMs` / `timeoutMs` | 副作用 | 使う相手 |
|---|---|---|---|---|---|
| [`repo.list`](repo.md#repolist) | `GET /api/repos` | 単発 | 1000 / - | なし | `browser` |
| [`repo.item.list`](repo.md#repoitemlist) | `GET /api/repos/{id}/items` | 単発 | 1000 / - | なし | - |
| [`repo.commit.list`](repo.md#repocommitlist) | `GET /api/repos/{id}/commits` | 単発 | 10000 / - | なし | `browser` |
| [`repo.create`](repo.md#repocreate) | `POST /api/repos` | チェーン (運び方は未確定) | 1000 / 65000 | あり | `browser` |
| [`repo.delete`](repo.md#repodelete) | `DELETE /api/repos/{id}` | 単発 | 1000 / - | あり | - |
| [`repo.refresh`](repo.md#reporefresh) | `POST /api/repos/{id}/refresh` | チェーン (運び方は未確定) | 1000 / 65000 | あり | - |
| [`repo.refresh-all`](repo.md#reporefresh-all) | `POST /api/repos/refresh` | チェーン (運び方は未確定) | 1000 / 610000 | あり | `browser` |

### 買い物

[shopping.md](shopping.md)

| 名前 | 口 | 答え方 | `waitMs` / `timeoutMs` | 副作用 | 使う相手 |
|---|---|---|---|---|---|
| [`shopping.config.read`](shopping.md#shoppingconfigread) | `GET /api/shopping/config` | 単発 | 1000 / - | なし | `browser` |
| [`shopping.config.replace`](shopping.md#shoppingconfigreplace) | `PUT /api/shopping/config` | 単発 | 1000 / - | あり | `browser` |
| [`shopping.deal.read`](shopping.md#shoppingdealread) | `GET /api/shopping/deals` | 単発 | 1000 / - | なし | `browser` |
| [`shopping.deal.refresh`](shopping.md#shoppingdealrefresh) | `POST /api/shopping/deals/refresh` | チェーン (運び方は未確定) | 1000 / 250000 | あり | `browser` |
| [`shopping.search`](shopping.md#shoppingsearch) | `POST /api/shopping/search` | チェーン (運び方は未確定) | 1000 / 250000 | なし | `browser` |

### 支出

[spending-log.md](spending-log.md)

| 名前 | 口 | 答え方 | `waitMs` / `timeoutMs` | 副作用 | 使う相手 |
|---|---|---|---|---|---|
| [`spending.sync`](spending-log.md#spendingsync) | `POST /api/spending-logs/sync` | チェーン (運び方は未確定) | 1000 / 30000 | あり | `browser` |
| [`spending.record.list`](spending-log.md#spendingrecordlist) | `GET /api/spending-logs` | 単発 | 1000 / - | なし | `browser` |
| [`spending.stay.read`](spending-log.md#spendingstayread) | `GET /api/spending-logs/stays` | 単発 | 1000 / - | なし | `browser` |
| [`spending.analytics.read`](spending-log.md#spendinganalyticsread) | `GET /api/spending-logs/analytics` | 単発 | 1000 / - | なし | `browser` |
| [`spending.advice-settings.read`](spending-log.md#spendingadvice-settingsread) | `GET /api/spending-logs/advice/settings` | 単発 | 1000 / - | なし | `browser` |
| [`spending.advice-settings.edit`](spending-log.md#spendingadvice-settingsedit) | `PUT /api/spending-logs/advice/settings` | 単発 | 1000 / - | あり | `browser` |
| [`spending.advice.list`](spending-log.md#spendingadvicelist) | `GET /api/spending-logs/advice` | 単発 | 1000 / - | なし | `browser` |
| [`spending.advice.make`](spending-log.md#spendingadvicemake) | `POST /api/spending-logs/advice` | チェーン (運び方は未確定) | 1000 / 190000 | あり | `browser` |

### タスク

[task.md](task.md)

| 名前 | 口 | 答え方 | `waitMs` / `timeoutMs` | 副作用 | 使う相手 |
|---|---|---|---|---|---|
| [`task.list`](task.md#tasklist) | `GET /api/tasks` | 単発 | 10000 / - | なし | `browser`、`memoria-mcp`、`memoria` (Discord の Bot)、`concordia` (C++ の版は Actio を直に読む)、`genius` (30 秒で諦める) |
| [`task.create`](task.md#taskcreate) | `POST /api/tasks` | 単発 | 10000 / - | あり | `browser`、`memoria-mcp`、`chrome-extension`、`memoria` (Discord の Bot)、`concordia` |
| [`task.edit`](task.md#taskedit) | `PATCH /api/tasks/{id}` | 単発 | 10000 / - | あり | `browser`、`memoria-mcp`、`memoria` (Discord の Bot) |
| [`task.delete`](task.md#taskdelete) | `DELETE /api/tasks/{id}` | 単発 | 10000 / - | あり | `browser` |
| [`task.category.list`](task.md#taskcategorylist) | `GET /api/tasks/categories` | 単発 | 10000 / - | なし | `browser`、`chrome-extension` |
| [`task.category.create`](task.md#taskcategorycreate) | `POST /api/tasks/categories` | 単発 | 10000 / - | あり | `browser` |
| [`task.category.delete`](task.md#taskcategorydelete) | `DELETE /api/tasks/categories/{name}` | 単発 | 10000 / - | あり | `browser` |
| [`task.share`](task.md#taskshare) | `POST /api/tasks/{id}/share/actio` | 単発 | 10000 / - | なし | `browser` |
| [`task.agent-run.start`](task.md#taskagent-runstart) | `POST /api/tasks/{id}/agent-run` | チェーン (運び方は未確定) | 1000 / 1860000 | あり | - |

### 乗車

[transit.md](transit.md)

| 名前 | 口 | 答え方 | `waitMs` / `timeoutMs` | 副作用 | 使う相手 |
|---|---|---|---|---|---|
| [`transit.config.read`](transit.md#transitconfigread) | `GET /api/transit/config` | 単発 | 1000 / - | なし | - |
| [`transit.station.suggest`](transit.md#transitstationsuggest) | `GET /api/transit/stations` | 単発 | 10000 / - | なし | - |
| [`transit.station.search`](transit.md#transitstationsearch) | `GET /api/transit/stations/local` | 単発 | 1000 / - | なし | - |
| [`transit.ride.list`](transit.md#transitridelist) | `GET /api/transit/rides` | 単発 | 1000 / - | なし | `browser` |
| [`transit.ride.create`](transit.md#transitridecreate) | `POST /api/transit/rides` | 単発 | 1000 / - | あり | `browser` |
| [`transit.ride.detect`](transit.md#transitridedetect) | `POST /api/transit/detect` | 単発 | 1000 / - | あり | `browser` |
| [`transit.ride.delete`](transit.md#transitridedelete) | `DELETE /api/transit/rides/{id}` | 単発 | 1000 / - | あり | `browser` |

### 天気

[weather.md](weather.md)

| 名前 | 口 | 答え方 | `waitMs` / `timeoutMs` | 副作用 | 使う相手 |
|---|---|---|---|---|---|
| [`weather.today.read`](weather.md#weathertodayread) | `GET /api/weather/today` | 単発 | 10000 / - | あり | `browser` |
| [`weather.forecast.read`](weather.md#weatherforecastread) | `GET /api/weather/forecast` | 単発 | 10000 / - | なし | - |
| [`weather.snapshot.read`](weather.md#weathersnapshotread) | `GET /api/weather/snapshot/{date}` | 単発 | 1000 / - | なし | `browser` |
| [`weather.snapshot.latest`](weather.md#weathersnapshotlatest) | `GET /api/weather/latest` | 単発 | 1000 / - | なし | - |
| [`weather.config.read`](weather.md#weatherconfigread) | `GET /api/weather/config` | 単発 | 1000 / - | なし | `browser` |
| [`weather.config.edit`](weather.md#weatherconfigedit) | `PATCH /api/weather/config` | 単発 | 1000 / - | あり | `browser` |
| [`weather.ensemble.make`](weather.md#weatherensemblemake) | `GET /api/weather/ensemble` | チェーン (運び方は未確定) | 1000 / 20000 | あり | `browser` |
| [`weather.ensemble.list`](weather.md#weatherensemblelist) | `GET /api/weather/ensemble/snapshots` | 単発 | 1000 / - | なし | - |
| [`weather.ensemble.read`](weather.md#weatherensembleread) | `GET /api/weather/ensemble/snapshot/{id}` | 単発 | 1000 / - | なし | - |
| [`weather.target.resolve`](weather.md#weathertargetresolve) | `GET /api/weather/targets` | チェーン (運び方は未確定) | 1000 / 65000 | あり | - |
| [`weather.briefing.make`](weather.md#weatherbriefingmake) | `GET /api/weather/briefing` | チェーン (運び方は未確定) | 1000 / 230000 | あり | `browser` |
| [`weather.source.read`](weather.md#weathersourceread) | `GET /api/weather/sources` | 単発 | 1000 / - | なし | `browser` |
| [`weather.source.edit`](weather.md#weathersourceedit) | `PATCH /api/weather/sources` | 単発 | 1000 / - | あり | `browser` |

### 作業場所

[workplace.md](workplace.md)

| 名前 | 口 | 答え方 | `waitMs` / `timeoutMs` | 副作用 | 使う相手 |
|---|---|---|---|---|---|
| [`workplace.list`](workplace.md#workplacelist) | `GET /api/work-locations` | 単発 | 1000 / - | なし | `browser` |
| [`workplace.create`](workplace.md#workplacecreate) | `POST /api/work-locations` | 単発 | 1000 / - | あり | `browser` |
| [`workplace.edit`](workplace.md#workplaceedit) | `PATCH /api/work-locations/{id}` | 単発 | 1000 / - | あり | `browser` |
| [`workplace.delete`](workplace.md#workplacedelete) | `DELETE /api/work-locations/{id}` | 単発 | 1000 / - | あり | `browser` |
| [`workplace.place.resolve`](workplace.md#workplaceplaceresolve) | `POST /api/work-locations/resolve-place` | 単発 | 10000 / - | なし | - |
| [`workplace.checkin.position`](workplace.md#workplacecheckinposition) | `POST /api/work-locations/checkin` | 単発 | 1000 / - | あり | `browser` |
| [`workplace.checkin.wifi`](workplace.md#workplacecheckinwifi) | `POST /api/work-locations/wifi-checkin` | 単発 | 1000 / - | あり | `desktop` (デスクトップの常駐) |
| [`workplace.session.read`](workplace.md#workplacesessionread) | `GET /api/work-sessions` | 単発 | 1000 / - | なし | `browser` |
| [`wifi.current.read`](workplace.md#wificurrentread) | `GET /api/wifi/current` | 単発 | 10000 / - | なし | `browser` |

## API でない口

| 口 | 内容 |
|---|---|
| `/ui/*`、`/`、`/index.html` | HTML を返す画面。中で上の API を呼ぶ。形は決まりとして外へ約束しない。[`同じ端末`](common.md#来てよい相手) |
| `memoria-server` のサブコマンド | `migrate`、`code-volume`、`check-ai-notes`。使い方は `native/server/src/main.cpp` の頭にある |
| `memoria-mcp` | MCP の道具と、`hook`、`install-git-hook`。[feature/mcp-server.md](../feature/mcp-server.md) |
| MQTT | OwnTracks の位置の購読。[feature/gps.md](../feature/gps.md) |

## C++ の版に無い口

次の文書の口は、Node の版にも C++ の版にも無いか、C++ へ移さないと決めたもの。設計の記録として残す。

| 文書 | 口 | 理由 |
|---|---|---|
| [alexa.md](alexa.md) | `/api/alexa/skill` | 使っていないので移さない (2026-12-24 の決定、[plan/cpp-port.md](../plan/cpp-port.md) 7 章) |
| [multi.md](multi.md) | `/api/multi/*`、`/api/setup/*` | 共有サーバーへの切り替え。コードに無い |
| [hub-social.md](hub-social.md) | `/api/social/*`、`/api/feed`、`/api/achievements*`、`/api/dig-rooms*` | 共有サーバーの設計。コードに無い |
| [hub-sync.md](hub-sync.md) | `/api/auth/cernere/*`、`/api/hubs*`、`/api/data/*` | 同上 |

タスクの整理 (`/api/task-triage*`) と確認 (`/api/task-review*`)、Legatus の古い経路 (`/api/legatus/*`、`/api/visits/external*`) も移さない。

`schema/` には、[LUDIARS のアプリの紹介の形](schema/ludiars-app-manifest.schema.json) がある。
