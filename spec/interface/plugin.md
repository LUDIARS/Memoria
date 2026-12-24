# plugin — Memoria の中のアプリ

本体に組み込んだアプリの一覧と、アプリが残した数の推移。今あるアプリはふるさと納税 ([furusato.md](furusato.md)) だけ。正本は `native/server/src/user_apps/`。
失敗の形は `{ ok: false, error }` で、ほかの口と違う。

## 共通

全部の口に当てはまる決まり (来てよい相手、本文の上限、`error` の形、停止中の答え) は [common.md](common.md) にある。
この文書の API に共通する項目は次のとおり。各節には、ここと違う所だけを書く。

| 項目 | 内容 |
|---|---|
| 版 | 1。項目の追加は互換、名前と意味の変更は互換でない |
| 認証と認可 | `同じ端末` |
| 使う相手 | `browser` (画面 `/ui/userapps`) |
| `waitMs` | 1000 |

## plugin.list

| 項目 | 内容 |
|---|---|
| 目的 | 入っているアプリを一覧する |
| 口 | `GET /api/plugins` |
| 副作用 | なし |

要求の項目は無い。

成功は `200 { ok: true, plugins: { id, name, icon, description, url, status }[] }`。`status` は `ready` か `inactive`。`inactive` は、起動してからまだ開いていないこと。

| 入力・状況 | 期待結果 |
|---|---|
| 起動した直後 | `furusato-nozei` が `inactive` |

## plugin.reload

| 項目 | 内容 |
|---|---|
| 目的 | 画面の読み直しの押しボタン。読み直すものは無く、今の様子を返すだけ |
| 口 | `POST /api/plugins/{id}/reload` |
| 副作用 | なし |

要求の項目は無い。

成功は `200 { ok: true, plugin }`。

| `code` (今は HTTP の番号と `error`) | `retryable` | 条件 | 復旧 |
|---|---|---|---|
| 404 `unknown plugin` | 0 | その `id` が無い | 一覧を読み直す |

| 入力・状況 | 期待結果 |
|---|---|
| `furusato-nozei` | 一覧と同じ形 |

## plugin.trend.read

| 項目 | 内容 |
|---|---|
| 目的 | アプリが残した数の推移を読む |
| 口 | `GET /api/plugins/{id}/trends` |
| 副作用 | なし |

| 項目 | 型 | 必須 | 値域 |
|---|---|---|---|
| `series` | 文字列 | 任意 | 系列の名前 |
| `since` | ISO 8601 の UTC | 任意 | この時刻から後。文字列として比べる |
| `limit` | 数 | 任意 | 既定 500、1〜5000 に寄せる |

成功は `200 { ok: true, series: string[], points: { plugin_id, series, value, unit, at }[] }`。`points` は古い順に `limit` 件なので、多いときは `since` で新しい側を選ぶ。知らない `id` は断らず、空を返す。

| 入力・状況 | 期待結果 |
|---|---|
| `limit=0` | 1 件 |

## plugin.catalog.read

| 項目 | 内容 |
|---|---|
| 目的 | アプリの配信元の一覧を読む。C++ の版には、配信元から足す仕組みが無い |
| 口 | `GET /api/plugin-packages/catalog` |
| 副作用 | なし |
| 使う相手 | なし。TS の版の画面が使っていた |

要求の項目は無い。

いつも `503 { ok: false, error }` を返す。

| `code` (今は HTTP の番号と `error`) | `retryable` | 条件 | 復旧 |
|---|---|---|---|
| 503 `配信先はまだ設定されていません。…` | 0 | C++ の版ではいつも | 待っても変わらない。使わない |

| 入力・状況 | 期待結果 |
|---|---|
| いつでも | 503 |
