# C++ 移行の棚卸し (Node 版の現状)

作成 2026-12-24、基点 `main` 1187cb1。計画は [cpp-port.md](cpp-port.md)。
経路・表・環境変数はソースから機械的に拾ったもの。移植した経路が漏れていないかを数えるときの元にする。

## 1. HTTP の経路

計 385 経路 (静的配信と WebSocket `/ws/locations` は別)。

- `server/books/router.ts` (18): `GET /api/books`、`POST /api/books`、`PATCH /api/books/:id`、`DELETE /api/books/:id`、`POST /api/books/lookup`、`POST /api/books/:id/enrich`、`POST /api/books/enrich-missing`、`GET /api/books/new-releases`、`POST /api/books/new-releases/check`、`POST /api/books/new-releases/:id/dismiss`、`GET /api/books/suggestions`、`POST /api/books/suggestions/refresh`、`POST /api/books/suggestions/:id/dismiss`、`POST /api/books/run-weekly`、`GET /api/books/import/state`、`POST /api/books/import`、`GET /api/books/config`、`PUT /api/books/config`
- `server/clever-search/router.ts` (3): `POST /api/clever-search`、`GET /api/clever-search/reports`、`GET /api/clever-search/reports/:id`
- `server/dev-throughput/router.ts` (2): `GET /api/dev-throughput`、`POST /api/dev-throughput/sync`
- `server/diary/sections-router.ts` (4): `GET /api/diary/:date/sections`、`GET /api/diary/:date/sections/:source`、`PUT /api/diary/:date/sections/:source`、`DELETE /api/diary/:date/sections/:source`
- `server/error-log/router.ts` (1): `GET /api/error-log`
- `server/goals/router.ts` (1): `GET /api/goal-evals`
- `server/index.ts` (2): `GET /.well-known/corpus-service.json`、`GET /`
- `server/llm-usage/router.ts` (4): `GET /api/llm-usage`、`GET /api/llm-usage/sync`、`GET /api/llm-usage/remaining`、`POST /api/llm-usage/sync`
- `server/plugins/package-router.ts` (5): `GET /api/plugin-packages/installed`、`GET /api/plugin-packages/catalog`、`POST /api/plugin-packages/install`、`POST /api/plugin-packages/use-version`、`POST /api/plugin-packages/uninstall`
- `server/rail-status/router.ts` (1): `GET /api/rail-status/kanto`
- `server/release-watch/router.ts` (4): `GET /api/release-watch/config`、`PUT /api/release-watch/config`、`GET /api/release-watch/digest`、`POST /api/release-watch/refresh`
- `server/roadmap/router.ts` (2): `GET /api/roadmaps`、`GET /api/public-goals`
- `server/routes/activity.ts` (13): `GET /api/activity/apps`、`GET /api/activity/apps/recent`、`POST /api/activity/apps/sample-now`、`GET /api/activity/applications`、`PATCH /api/activity/applications/:processName`、`POST /api/activity/applications/:processName/classify-now`、`GET /api/activity/games`、`GET /api/activity/work-time`、`GET /api/activity/steam/recent`、`POST /api/activity/steam/sample-now`、`POST /api/activity/steam/resolve-now`、`PATCH /api/activity/settings`、`GET /api/activity/settings`
- `server/routes/agent.ts` (9): `GET /api/agent-projects`、`POST /api/agent-projects`、`PATCH /api/agent-projects/:id`、`DELETE /api/agent-projects/:id`、`POST /api/tasks/:id/agent-run`、`GET /api/agent-runs`、`GET /api/agent-runs/:id`、`GET /api/agent-runs/:id/log`、`POST /api/agent-runs/:id/cancel`
- `server/routes/ai-hub.ts` (15): `PUT /api/ai/articles/imports/:key`、`GET /api/ai/articles`、`GET /api/ai/tags`、`POST /api/ai/articles/repair-bodies`、`POST /api/ai/articles/retag`、`GET /api/ai/articles/:id`、`GET /api/ai/articles/:id/export.md`、`POST /api/ai/articles/:id/transcribe`、`GET /api/ai/seeds`、`POST /api/ai/seeds/:id/request`、`POST /api/ai/seeds/:id/dismiss`、`GET /api/ai/advice/latest`、`GET /api/ai/digest/candidates`、`POST /api/ai/digest/run-now`、`POST /api/ai/advice/run-now`
- `server/routes/alexa.ts` (1): `POST /api/alexa/skill`
- `server/routes/attendance.ts` (2): `POST /api/attendance/ingest`、`GET /api/attendance/recent`
- `server/routes/blackbox.ts` (5): `GET /api/blackbox/decisions`、`POST /api/blackbox/decisions/:id/verdict`、`GET /api/blackbox/rules`、`POST /api/blackbox/rules/:id/toggle`、`POST /api/blackbox/rules`
- `server/routes/bookmark.ts` (9): `POST /api/bookmark`、`GET /api/bookmarks`、`GET /api/bookmarks/:id`、`PATCH /api/bookmarks/:id`、`DELETE /api/bookmarks/:id`、`POST /api/bookmarks/:id/resummarize`、`GET /api/bookmarks/:id/html`、`GET /api/bookmarks/:id/accesses`、`POST /api/bookmarks/from-url`
- `server/routes/briefing.ts` (2): `GET /api/briefing/preview`、`POST /api/briefing/test`
- `server/routes/config.ts` (18): `GET /api/setup-docs`、`GET /api/setup-docs/:key`、`GET /api/privacy/settings`、`PATCH /api/privacy/settings`、`GET /api/llm/config`、`PATCH /api/llm/config`、`GET /api/queue`、`GET /api/queue/items`、`GET /api/maps/config`、`PATCH /api/maps/config`、`POST /api/maps/config/auto-fetch`、`GET /api/server/info`、`GET /api/tutorial/status`、`POST /api/tutorial/complete`、`POST /api/tutorial/reset`、`GET /api/locations/settings`、`POST /api/locations/settings/regenerate`、`DELETE /api/locations/settings/key`
- `server/routes/diary.ts` (14): `GET /api/diary`、`GET /api/diary/settings`、`POST /api/diary/settings`、`POST /api/diary/test-github`、`GET /api/diary/:date`、`GET /api/diary/:date/bookmarks`、`GET /api/diary/:date/digs`、`POST /api/diary/:date/generate`、`PATCH /api/diary/:date`、`DELETE /api/diary/:date`、`GET /api/weekly`、`GET /api/weekly/:weekStart`、`POST /api/weekly/:weekStart/generate`、`DELETE /api/weekly/:weekStart`
- `server/routes/dict.ts` (20): `POST /api/wordcloud`、`GET /api/wordcloud`、`GET /api/wordcloud/:id`、`GET /api/wordcloud/:id/graph`、`GET /api/wordcloud/:id/siblings`、`POST /api/wordcloud/merge`、`POST /api/wordcloud/validate-word`、`POST /api/bookmarks/:id/wordcloud`、`GET /api/bookmarks/:id/wordcloud`、`GET /api/dictionary`、`GET /api/dictionary/:id`、`GET /api/stopwords`、`POST /api/stopwords`、`DELETE /api/stopwords/:word`、`POST /api/dictionary`、`PATCH /api/dictionary/:id`、`DELETE /api/dictionary/:id`、`POST /api/dictionary/:id/links`、`DELETE /api/dictionary/:id/links`、`POST /api/dictionary/upsert-from-source`
- `server/routes/dig.ts` (8): `POST /api/dig`、`GET /api/dig/by-review`、`GET /api/dig/engines`、`GET /api/dig/themes`、`GET /api/dig`、`GET /api/dig/:id`、`DELETE /api/dig/:id`、`POST /api/dig/:id/save`
- `server/routes/discord.ts` (7): `GET /api/discord/config`、`PATCH /api/discord/config`、`GET /api/discord/notify-triggers`、`PUT /api/discord/notify-triggers`、`POST /api/discord/notify-triggers/:id/test`、`POST /api/discord/recommend/post-now`、`POST /api/discord/announce`
- `server/routes/domain.ts` (7): `POST /api/domains/from-url`、`GET /api/domains`、`GET /api/domains/:domain`、`PATCH /api/domains/:domain`、`POST /api/domains/:domain/regenerate`、`DELETE /api/domains/:domain`、`POST /api/domains/recatalog-all`
- `server/routes/extension-rules.ts` (2): `GET /api/extension/rules`、`PUT /api/extension/rules`
- `server/routes/home-presence.ts` (3): `GET /api/home-presence`、`PUT /api/home-presence`、`POST /api/home-presence/rules/:id/test`
- `server/routes/impl.ts` (5): `GET /api/implementation-notes`、`POST /api/implementation-notes`、`PATCH /api/implementation-notes/:id`、`DELETE /api/implementation-notes/:id`、`POST /api/implementation-notes/:id/share`
- `server/routes/line-relay.ts` (5): `POST /api/integrations/line/webhook`、`GET /api/line/relay`、`POST /api/line/relay/token`、`DELETE /api/line/relay/token`、`POST /api/line/relay/link-code`
- `server/routes/line.ts` (3): `GET /api/line/settings`、`PUT /api/line/settings`、`POST /api/line/test`
- `server/routes/location.ts` (12): `POST /api/legatus/location-summary`、`POST /api/locations/ingest`、`GET /api/tracks/settings`、`PATCH /api/tracks/settings`、`GET /api/locations/recent`、`GET /api/locations/latest`、`GET /api/locations`、`GET /api/locations/days`、`DELETE /api/locations`、`GET /api/locations/resolve-debug`、`POST /api/locations/resolve-all`、`POST /api/locations/compress`
- `server/routes/meal.ts` (11): `POST /api/meals`、`POST /api/meals/manual`、`GET /api/meals`、`GET /api/meals/:id`、`GET /api/meals/:id/photo`、`PATCH /api/meals/:id`、`DELETE /api/meals/:id`、`POST /api/meals/:id/reanalyze`、`POST /api/meals/:id/additions`、`PATCH /api/meals/:id/additions/:idx`、`DELETE /api/meals/:id/additions/:idx`
- `server/routes/metrics.ts` (2): `GET /api/health`、`GET /api/metrics/memory`
- `server/routes/misc.ts` (3): `POST /api/export`、`POST /api/import`、`GET /share`
- `server/routes/notifications.ts` (1): `POST /api/notifications`
- `server/routes/packet-monitor.ts` (10): `GET /api/packet-monitor/summary`、`GET /api/packet-monitor/well-known`、`GET /api/packet-monitor/processes`、`GET /api/packet-monitor/registered`、`POST /api/packet-monitor/registered`、`DELETE /api/packet-monitor/registered/:key`、`POST /api/packet-monitor/lookup-ptr`、`POST /api/packet-monitor/identify-with-ai`、`POST /api/packet-monitor/identify-process`、`POST /api/packet-monitor/inspect`
- `server/routes/personality-export.ts` (5): `GET /api/personality-export/status`、`PATCH /api/personality-export/settings`、`POST /api/personality-export/token`、`DELETE /api/personality-export/token`、`GET /api/external/personality-features`
- `server/routes/plugins.ts` (3): `GET /api/plugins`、`POST /api/plugins/:id/reload`、`GET /api/plugins/:id/trends`
- `server/routes/push.ts` (5): `GET /api/push/vapid-public-key`、`POST /api/push/subscribe`、`GET /api/push/subscriptions`、`DELETE /api/push/subscriptions/:id`、`POST /api/push/test`
- `server/routes/repo.ts` (7): `GET /api/repos`、`GET /api/repos/:id/items`、`GET /api/repos/:id/commits`、`POST /api/repos`、`DELETE /api/repos/:id`、`POST /api/repos/:id/refresh`、`POST /api/repos/refresh`
- `server/routes/rss.ts` (23): `GET /api/rss/presets`、`POST /api/rss/discover`、`GET /api/rss/feeds`、`POST /api/rss/feeds`、`PATCH /api/rss/feeds/:id`、`DELETE /api/rss/feeds/:id`、`POST /api/rss/feeds/:id/refresh`、`POST /api/rss/refresh`、`GET /api/rss/articles`、`POST /api/rss/articles/:id/read`、`POST /api/rss/articles/:id/star`、`POST /api/rss/articles/:id/score`、`POST /api/rss/articles/:id/summarize`、`GET /api/rss/digest`、`POST /api/rss/digest`、`POST /api/rss/discord-post`、`GET /api/rss/interests`、`POST /api/rss/interests`、`PATCH /api/rss/interests/:id`、`DELETE /api/rss/interests/:id`、`POST /api/rss/rescore`、`GET /api/rss/settings`、`PATCH /api/rss/settings`
- `server/routes/shopping.ts` (5): `GET /api/shopping/config`、`PUT /api/shopping/config`、`GET /api/shopping/deals`、`POST /api/shopping/deals/refresh`、`POST /api/shopping/search`
- `server/routes/staleness.ts` (1): `GET /api/staleness`
- `server/routes/task-review.ts` (4): `GET /api/task-reviews`、`POST /api/task-reviews/run-now`、`POST /api/task-reviews/:id/apply`、`POST /api/task-reviews/:id/dismiss`
- `server/routes/task.ts` (10): `GET /api/tasks`、`GET /api/tasks/categories`、`POST /api/tasks/categories`、`DELETE /api/tasks/categories/:name`、`POST /api/tasks`、`PATCH /api/tasks/:id`、`DELETE /api/tasks/:id`、`POST /api/tasks/:id/share/actio`、`POST /api/external-chat/messages`、`GET /api/external-chat/messages`
- `server/routes/transit.ts` (7): `GET /api/transit/config`、`GET /api/transit/stations`、`GET /api/transit/stations/local`、`POST /api/transit/rides`、`GET /api/transit/rides`、`POST /api/transit/detect`、`DELETE /api/transit/rides/:id`
- `server/routes/visit.ts` (32): `GET /api/trends/categories`、`GET /api/trends/category-diff`、`GET /api/trends/timeline`、`GET /api/trends/domains`、`GET /api/trends/visit-domains`、`GET /api/trends/work-hours`、`GET /api/trends/keywords`、`GET /api/trends/gps-walking`、`GET /api/trends/github`、`GET /api/recommendations`、`POST /api/recommendations/not-useful`、`POST /api/recommendations/run`、`POST /api/recommendations/cancel`、`GET /api/recommendations/runs`、`GET /api/recommendations/runs/:id`、`GET /api/categories`、`GET /api/extension/status`、`POST /api/access`、`GET /api/visits/unsaved`、`GET /api/visits/suggested`、`GET /api/visits/unsaved/count`、`DELETE /api/visits`、`POST /api/visits/bookmark`、`GET /api/external/stats`、`GET /api/visits/external/stats`、`POST /api/visits/external`、`POST /api/activity/event`、`GET /api/activity/events`、`GET /api/worklog/server-events`、`GET /api/worklog/browsing`、`GET /api/events`、`GET /api/uptime`
- `server/routes/weather.ts` (13): `GET /api/weather/today`、`GET /api/weather/forecast`、`GET /api/weather/snapshot/:date`、`GET /api/weather/config`、`PATCH /api/weather/config`、`GET /api/weather/latest`、`GET /api/weather/ensemble`、`GET /api/weather/ensemble/snapshots`、`GET /api/weather/ensemble/snapshot/:id`、`GET /api/weather/targets`、`GET /api/weather/briefing`、`GET /api/weather/sources`、`PATCH /api/weather/sources`
- `server/routes/workplace.ts` (9): `GET /api/wifi/current`、`GET /api/work-locations`、`POST /api/work-locations`、`PATCH /api/work-locations/:id`、`DELETE /api/work-locations/:id`、`POST /api/work-locations/resolve-place`、`POST /api/work-locations/checkin`、`POST /api/work-locations/wifi-checkin`、`GET /api/work-sessions`
- `server/spending-log/advice-router.ts` (4): `GET /api/spending-logs/advice/settings`、`PUT /api/spending-logs/advice/settings`、`GET /api/spending-logs/advice`、`POST /api/spending-logs/advice`
- `server/spending-log/insight-router.ts` (2): `GET /api/spending-logs/stays`、`GET /api/spending-logs/analytics`
- `server/spending-log/sync-router.ts` (2): `GET /api/spending-logs`、`POST /api/spending-logs/sync`
- `server/tabula/browser-proxy.ts` (2): `GET /tabula`、`ALL /tabula/*`
- `server/tabula/reader.ts` (2): `GET /pages`、`GET /pages/:id`
- `server/tabula/routes.ts` (7): `GET /api/tabula`、`POST /api/notes/from-chat`、`POST /api/notes/from-notion`、`POST /api/notes/from-text`、`POST /api/bookmarks/:id/reparse`、`ALL /api/notes`、`ALL /api/notes/*`
- `server/task-triage/router.ts` (7): `GET /api/task-triage/session`、`POST /api/task-triage/session`、`GET /api/task-triage/sessions`、`GET /api/task-triage/session/:id`、`POST /api/task-triage/session/:id/decide`、`POST /api/task-triage/session/:id/suggest`、`POST /api/task-triage/session/:id/finish`
- `server/tendentia-link/router.ts` (1): `GET /api/tendentia/summary`

## 2. DB の表

1 つの SQLite (`data/memoria.db`、WAL、foreign_keys ON)。スキーマの版番号は無く、起動のたびに `CREATE TABLE IF NOT EXISTS` と「列が無ければ `ALTER TABLE`」で揃える。

- `server/books/schema.ts` (4): `books`、`book_new_releases`、`book_suggestions`、`book_suggestion_blocks`
- `server/clever-search/schema.ts` (3): `clever_search_sources`、`clever_search_fts`、`clever_search_reports`
- `server/db.ts` (47): `bookmarks`、`bookmark_categories`、`accesses`、`dig_sessions`、`recommendation_dismissals`、`page_visits`、`page_metadata`、`domain_catalog`、`server_events`、`visit_events`、`activity_events`、`attendance_events`、`diary_entries`、`weekly_reports`、`diary_settings`、`app_settings`、`dictionary_entries`、`dictionary_links`、`word_clouds`、`gps_locations`、`app_samples`、`applications`、`steam_activity`、`steam_apps_cache`、`stations`、`transit_rides`、`weather_snapshots`、`weather_ensemble_snapshots`、`recommendation_not_useful`、`recommendation_runs`、`repo_watch`、`repo_watch_items`、`push_subscriptions`、`meals`、`implementation_notes`、`tasks`、`goal_eval_logs`、`agent_projects`、`agent_runs`、`work_locations`、`external_chat_messages`、`ai_articles`、`ai_article_seeds`、`ai_advice`、`achievement_redaction_terms`、`task_reviews`、`user_stopwords`
- `server/dev-throughput/code-additions-store.ts` (1): `dev_throughput_code_cache_v1`
- `server/dev-throughput/store.ts` (1): `dev_throughput_daily`
- `server/diary/sections-store.ts` (1): `diary_sections`
- `server/error-log/store.ts` (1): `app_http_errors`
- `server/line-relay/schema.ts` (3): `line_relay_links`、`line_relay_link_codes`、`line_relay_pending`
- `server/llm-usage/schema.ts` (4): `llm_usage_sources`、`llm_usage_records`、`llm_usage_responses`、`llm_inventory_snapshots`
- `server/plugins/framework-store.ts` (2): `plugin_diary_entries`、`plugin_trends`
- `server/rss/schema.ts` (4): `rss_feeds`、`rss_articles`、`rss_interests`、`rss_digests`
- `server/spending-log/schema.ts` (2): `sensitive_spending_logs`、`spending_advice_reports`
- `server/tabula/text-note.ts` (1): `external_notes`
- `server/task-triage/schema.ts` (2): `task_triage_sessions`、`task_triage_decisions`
- `server/tasks/identity.ts` (1): `actio_task_ids`

計 77 表。`@ludiars/blackbox` (Lapilli) が作る表とプラグインの表は別。

`data/` にある DB 以外のもの: `html/` (保存したページ)、`meals/` (写真)、`diary/<date>.json` (日記の大きな列の外出し)、`heartbeat.json`、WebPush の鍵、作業委託のログ、プラグインの DB。

## 3. 環境変数

- `ACTIO_API_TOKEN`: tasks/client.ts
- `ACTIO_URL`: tasks/client.ts
- `CLAUDE_CODE_GIT_BASH_PATH`: agent-dispatch.ts、desktop/src/main.ts、llm.ts
- `CODEX_HOME`: llm-usage/native-log-reader.ts
- `CONCORDIA_URL`: llm-usage/remaining.ts
- `DEV_THROUGHPUT_GITHUB_ORG`: dev-throughput/router.ts
- `ELECTRON_RUN_AS_NODE`: desktop/src/main.ts
- `GENIUS_URL`: llm-usage/inventory.ts
- `GITHUB_TOKEN`: dev-throughput/github-token.ts、release-watch/github-source.ts、scripts/code-volume.ts
- `INFISICAL_CLIENT_ID`: lib/env-bootstrap.ts
- `INFISICAL_CLIENT_SECRET`: lib/env-bootstrap.ts
- `INFISICAL_ENVIRONMENT`: lib/env-bootstrap.ts
- `INFISICAL_PROJECT_ID`: lib/env-bootstrap.ts
- `INFISICAL_SITE_URL`: lib/env-bootstrap.ts
- `LOCATIONS_INGEST_KEY`: lib/ingest-auth.ts、routes/config.ts、routes/visit.ts
- `LOG_WEAVER`: shared/contract-runtime.ts
- `LUDIARS_PAGES_SERVICES_PATH`: roadmap/public-goals.ts
- `LUDIARS_ROOT`: roadmap/aggregate.ts
- `MEMORIA_AGENT_TOKEN`: routes/agent.ts
- `MEMORIA_CLAUDE_BIN`: index.ts
- `MEMORIA_CONCORDIA_CHANNEL`: concordia-forward.ts
- `MEMORIA_CONCORDIA_FORWARD`: concordia-forward.ts
- `MEMORIA_CONCORDIA_URL`: concordia-forward.ts、llm-usage/remaining.ts
- `MEMORIA_DATA`: index.ts
- `MEMORIA_DB_KIND`: db/index.ts
- `MEMORIA_DB_PATH`: owntracks/config.ts
- `MEMORIA_DISCORD_BOT_TOKEN`: discord/settings.ts
- `MEMORIA_GH_TOKEN`: dev-throughput/github-token.ts、lib/queues.ts、routes/diary.ts、routes/repo.ts、routes/visit.ts、scripts/code-volume.ts
- `MEMORIA_GH_USER`: lib/queues.ts、routes/diary.ts、routes/visit.ts
- `MEMORIA_GITHUB_TOKEN`: release-watch/github-source.ts
- `MEMORIA_GIT_HOOK_DEBUG`: hooks/post-commit.mjs
- `MEMORIA_GOOGLE_GEOLOCATION_API_KEY`: wifi-location.ts
- `MEMORIA_LEGATUS_USER_ID`: lib/legatus-subscriber.ts
- `MEMORIA_LEGATUS_WS`: index.ts
- `MEMORIA_LEGATUS_WS_URL`: lib/legatus-subscriber.ts
- `MEMORIA_LLM_IMPORT_DAYS`: llm-usage/sync-window.ts
- `MEMORIA_MQTT_BROKER`: mqtt/broker.ts
- `MEMORIA_MQTT_BROKER_HOST`: mqtt/broker.ts
- `MEMORIA_MQTT_BROKER_PORT`: mqtt/broker.ts
- `MEMORIA_MQTT_CLIENT_ID`: owntracks/config.ts
- `MEMORIA_MQTT_PASSWORD`: mqtt/broker.ts、owntracks/config.ts
- `MEMORIA_MQTT_TOPIC`: mqtt/broker.ts、owntracks/config.ts
- `MEMORIA_MQTT_URL`: index.ts、owntracks/config.ts
- `MEMORIA_MQTT_USERNAME`: mqtt/broker.ts、owntracks/config.ts
- `MEMORIA_NODE_BIN`: desktop/src/main.ts
- `MEMORIA_PACKETMON_LOG_ROOT`: routes/packet-monitor.ts
- `MEMORIA_PLUGIN_CATALOG_TOKEN`: plugins/catalog-config.ts
- `MEMORIA_PLUGIN_CATALOG_URL`: plugins/catalog-config.ts
- `MEMORIA_PORT`: desktop/src/main.ts、discord/http.ts、index.ts
- `MEMORIA_SERVER_DIR`: desktop/src/main.ts
- `MEMORIA_SESSION_LOG_DIR`: ai-hub/session-log.ts
- `MEMORIA_STEAM_DIR`: lib/steam-vdf.ts
- `MEMORIA_TABULA_MODE`: tabula/connection.ts、tabula/local-access.ts
- `MEMORIA_TABULA_URL`: tabula/connection.ts
- `MEMORIA_TASK_BACKEND`: clever-search/live-search.ts、routes/task.ts、tasks/store.ts、tasks/test-backend.ts
- `MEMORIA_TSHARK_BIN`: routes/packet-monitor.ts
- `MEMORIA_URL`: hooks/claude-code-prompt.mjs、hooks/codex-prompt.mjs、hooks/post-commit.mjs、lib/mcp-server.ts、mcp-index.js
- `MEMORIA_USER_ID`: mqtt/broker.ts、owntracks/config.ts、wifi-location.ts
- `MEMORIA_WIFI_DEVICE_ID`: wifi-location.ts
- `MEMORIA_WIFI_INTERVAL_SEC`: wifi-location.ts
- `MEMORIA_WIFI_LOCATION`: wifi-location.ts
- `MEMORIA_WIFI_MIN_AP`: wifi-location.ts
- `PATH`: desktop/src/main.ts
- `QUAESTOR_URL`: spending-log/sync-router.ts
- `REVISOR_URL`: dev-throughput/router.ts
- `TABULA_IMPORT_TOKEN`: tabula/connection.ts
- `TABULA_PUBLIC_URL`: tabula/connection.ts
- `TABULA_READ_TOKEN`: tabula/connection.ts
- `TABULA_URL`: tabula/connection.ts
- `TENDENTIA_PUBLIC_URL`: tendentia-link/router.ts
- `TENDENTIA_URL`: tendentia-link/router.ts
- `USERPROFILE`: desktop/src/main.ts
- `VAPID_PRIVATE_KEY`: push.ts
- `VAPID_PUBLIC_KEY`: push.ts
- `VAPID_SUBJECT`: push.ts
- `VESTIGIUM_LOGS_DIR`: shared/contract-runtime.ts
