# note — ノートの取り込み API

文書は Tabula へ移った。ここに残るのは、外から文書を取り込む口と、前の口の案内だけである。画面と読み取りは [tabula.md](tabula.md)、仕様は [切り出し仕様](../feature/tabula-extraction.md)、後半の「前の版の API」は履歴の資料。正本は `native/server/src/tabula/note_routes.cpp`。

## 共通

全部の口に当てはまる決まり (来てよい相手、本文の上限、`error` の形、停止中の答え) は [common.md](common.md) にある。
この文書の API に共通する項目は次のとおり。各節には、ここと違う所だけを書く。

| 項目 | 内容 |
|---|---|
| 版 | 1。項目の追加は互換、名前と意味の変更は互換でない |
| 認証と認可 | `同じ端末` のうえで、`手元の Tabula` ([tabula.md](tabula.md#共通) と同じ) |
| 使う相手 | 各節に書く |
| `waitMs` | 10000 |
| 本文 | 16 MiB まで。1 MiB を超える分は `同じ端末` だけ |
| 待ちの割り振り | Tabula の取り込みを 1 回待つ。今の待ちは 20 秒で、15 秒で諦める `concordia` より長い。9 秒へ縮める |
| 出し直し | 取り込む中身のハッシュを Tabula へ鍵として渡すので、同じ中身を出し直しても文書は増えない |

## note.import.chat

| 項目 | 内容 |
|---|---|
| 目的 | AI との会話のページを、文書にして取り込む |
| 口 | `POST /api/notes/from-chat` |
| 認証と認可 | `同じ端末` のうえで、`手元の Tabula`。拡張機能の出所 (`chrome-extension://…`) は同じ出所と見なさないので、今の C++ の版では、拡張機能からの取り込みが 403 になる (2026-12-25 に、この版を動かして確かめた)。拡張機能の出所を通す必要がある |
| 副作用 | Tabula に文書を作る。会話の各文を [外部のチャット](extension.md) にも残す |
| 使う相手 | `extension` |

| 項目 | 型 | 必須 | 値域 |
|---|---|---|---|
| `source` | 文字列 | 必須 | `chatgpt`、`claude`、`gemini` |
| `messages` | `{ role, text, ts? }` の配列 | 必須 | 20000 件まで |
| `title` | 文字列 | 任意 | 200 文字で切る |
| `url`、`conversation_id`、`memo` | 文字列 | 任意 |  |
| `also_create_note` | 真偽 | 任意 | false なら Tabula には作らず、文だけを残す |

成功は `201`。Tabula の応答 (`note: { id, … }, url, …`) に `messages_saved` を足す。`also_create_note: false` なら `200 { note: null, messages_saved }`。同じ会話を出し直すと、文書は増えないが、外部のチャットの文は重なる。

| `code` (今は HTTP の番号と `error`) | `retryable` | 条件 | 復旧 |
|---|---|---|---|
| 400 `invalid chat extraction` | 0 | `source` か `messages` が違う | 直す |
| 403 `same-machine access required` | 0 | 拡張機能から呼んだ | 直すまでは取り込めない |
| 502 `invalid JSON body` | 0 | 読めない本文。400 で断るように直す | 要求を直す |
| 502 (理由の文) | 1 | Tabula が答えない、2xx 以外、設定が無い | Tabula を確かめる |
| 503 `stopping` | 1 | 本体が止まる途中 | 起動してから出し直す |

| 入力・状況 | 期待結果 |
|---|---|
| Tabula が止まっている | 502。外部のチャットにも残さない |

## note.import.notion

| 項目 | 内容 |
|---|---|
| 目的 | Notion のページを、文書にして取り込む |
| 口 | `POST /api/notes/from-notion` |
| 認証と認可 | `同じ端末` のうえで、`手元の Tabula`。拡張機能の出所 (`chrome-extension://…`) は同じ出所と見なさないので、今の C++ の版では、拡張機能からの取り込みが 403 になる (2026-12-25 に、この版を動かして確かめた)。拡張機能の出所を通す必要がある |
| 副作用 | Tabula に文書を作る。`also_bookmark` なら、しおりも足す |
| 使う相手 | `extension` |

| 項目 | 型 | 必須 | 値域 |
|---|---|---|---|
| `url`、`title` | 文字列 | 必須 | `title` は 200 文字で切る |
| `blocks` | `NotionExtractedBlock` の配列 | 必須 | 20000 件まで。形は下の「前の版の API」にある |
| `page_id`、`memo` | 文字列か null | 任意 |  |
| `also_bookmark` | 真偽 | 任意 | 既定 false |

成功は `201`。Tabula の応答に `blocks_inserted, bookmark_id` を足す。

| `code` (今は HTTP の番号と `error`) | `retryable` | 条件 | 復旧 |
|---|---|---|---|
| 400 `invalid Notion extraction` | 0 | 必須の項目が違う | 直す |
| 403 `same-machine access required` | 0 | 拡張機能から呼んだ | 直すまでは取り込めない |
| 502 `invalid JSON body` | 0 | 読めない本文。400 で断るように直す | 要求を直す |
| 502 (理由の文) | 1 | Tabula が答えない、2xx 以外、設定が無い | Tabula を確かめる |
| 503 `stopping` | 1 | 本体が止まる途中 | 起動してから出し直す |

| 入力・状況 | 期待結果 |
|---|---|
| 同じページを 2 回 | 文書は一つのまま |

## note.import.text

| 項目 | 内容 |
|---|---|
| 目的 | ほかのサービスが、Markdown の文書を取り込む |
| 口 | `POST /api/notes/from-text` |
| 副作用 | Tabula に文書を作り、`external_id` との対応を残す |
| 使う相手 | `concordia` (日ごとの目標。15 秒で諦める) |

| 項目 | 型 | 必須 | 値域 |
|---|---|---|---|
| `external_id` | 文字列 | 必須 | 1〜200 文字 (UTF-16)。送り元で一つに決まる ID |
| `title` | 文字列 | 必須 | 1〜200 文字 |
| `markdown` | 文字列 | 必須 | 200 KiB まで |
| `source` | 文字列 | 必須 | 英小文字、数字、`-` の 1〜64 文字 |

成功は `{ note: { id }, url, external_id, created }`。新しければ 201、前からあれば 200。同じ `external_id` は作らずに前のものを返し、同時に 2 つ来ても一つだけ作る。中身が変わっていても書き換えない。対応は、Tabula への取り込みが成功した後にだけ残す。詳しくは [local-tabula.md](../feature/local-tabula.md) の SPEC-MM-TABULA-TEXT-IMPORT。

| `code` (今は HTTP の番号と `error`) | `retryable` | 条件 | 復旧 |
|---|---|---|---|
| 400 `external_id must be 1..200 chars`、`invalid source`、`title is required`、`title exceeds 200 chars`、`markdown is required`、`markdown exceeds 200KB` | 0 | 項目が違う | 直す |
| 502 (理由の文) | 1 | Tabula が答えない、2xx 以外、設定が無い | Tabula を確かめる |
| 503 `stopping` | 1 | 本体が止まる途中 | 起動してから出し直す |

| 入力・状況 | 期待結果 |
|---|---|
| 答えが切れて出し直す | 同じ文書が 200 で返る |

## note.import.reparse

| 項目 | 内容 |
|---|---|
| 目的 | 保存したしおりの HTML から、文書を作り直す |
| 口 | `POST /api/bookmarks/{id}/reparse` |
| 副作用 | Tabula に文書を作る。外部のチャットには残さない |
| 使う相手 | 今は呼ぶ所が無い |

| 項目 | 型 | 必須 | 値域 |
|---|---|---|---|
| `kind` | 文字列 | 任意 | `chat`、`notion`。省くと `url` から決める |
| `chat_source` | 文字列 | 任意 | `chatgpt`、`claude`、`gemini`。省くと `url` から決める |
| `memo` | 文字列 | 任意 | 文書の頭に付ける |

成功は `201`。Tabula の応答に `ok: true, kind, blocks_inserted, messages_count` を足す。会話でも Notion でもないページは、そのまま写して `kind: "bookmark"` にする。

| `code` (今は HTTP の番号と `error`) | `retryable` | 条件 | 復旧 |
|---|---|---|---|
| 400 `invalid id` | 0 | 整数でない | 直す |
| 404 `bookmark snapshot not found` | 0 | しおりか、保存した HTML が無い | 保存し直す |
| 422 `snapshot contained no document` | 0 | 会話も本文も読み取れない (中身を後から描くページなど) | 拡張機能で取り込む |
| 502 `invalid JSON body` | 0 | 読めない本文。400 で断るように直す | 要求を直す |
| 502 (理由の文) | 1 | Tabula が答えない、2xx 以外、設定が無い | Tabula を確かめる |
| 503 `stopping` | 1 | 本体が止まる途中 | 起動してから出し直す |

| 入力・状況 | 期待結果 |
|---|---|
| 保存したファイルだけが消えている | 502 `cannot read the saved snapshot` |

## note.moved

| 項目 | 内容 |
|---|---|
| 目的 | 前の版のノートの口。Tabula へ移ったことを知らせる |
| 口 | `GET /api/notes/{path:*}`、`POST /api/notes/{path:*}`、`PUT /api/notes/{path:*}`、`PATCH /api/notes/{path:*}`、`DELETE /api/notes/{path:*}` |
| 副作用 | なし |
| 使う相手 | なし |
| `waitMs` | 1000。Tabula には聞かない |

要求の項目は無い。

いつも `410 { error: "notes_moved_to_tabula", url }`。`GET /api/notes` (下に何も付かない) も同じ。

| `code` (今は HTTP の番号と `error`) | `retryable` | 条件 | 復旧 |
|---|---|---|---|
| 410 `notes_moved_to_tabula` | 0 | いつも | `url` を開く |

| 入力・状況 | 期待結果 |
|---|---|
| 前の拡張機能がノートを読む | 410 と `url` |

## 前の版の API (履歴)

> 履歴の資料。ここの口は、上の `note.moved` のとおり 410 を返す。

ノート (UUID 管理) の CRUD + ブロック編集 + コメント集合 + 拡張連携。

### ノート (ヘッダ)

| method | path | req | res |
|---|---|---|---|
| GET | `/api/notes` | `?q=&limit=&offset=&kind=&bookmark_id=` | `{ items: NoteSummary[]; total: number }` |
| GET | `/api/notes/:uuid` | — | `NoteWithBlocks` |
| GET | `/api/notes/:uuid/bookmark-html` | — | `text/html` (sandboxed iframe 用) |
| POST | `/api/notes` | `NoteCreateRequest` | `NoteRow` |
| PATCH | `/api/notes/:uuid` | `NoteUpdateRequest` | `NoteRow` |
| DELETE | `/api/notes/:uuid` | — | `{ ok: true }` |

`POST /api/notes` の body に `bookmark_id` を含めると、 そのブックマークをベースとした note が作成される (`kind='bookmark'` 強制、 `title` 未指定なら bookmark のタイトルを継承)。 通常ノート (`kind != 'bookmark'`) には `bookmark_id` を設定できない (サーバ側で無視)。

`PATCH /api/notes/:uuid` で `bookmark_id` を変更できるのは **null への解除のみ** (= bookmark を切り離す)。 通常ノートに後から bookmark_id を貼り付けることはできない。

`GET /api/notes/:uuid/bookmark-html` は `kind='bookmark'` ノートでのみ 200 を返す (それ以外は 404)。 `<iframe sandbox="allow-same-origin allow-popups allow-forms">` での読み込みを想定。

### ブロック

| method | path | req | res |
|---|---|---|---|
| POST | `/api/notes/:uuid/blocks` | `BlockCreateRequest` | `NoteBlockRow` |
| PATCH | `/api/notes/:uuid/blocks/:blockUuid` | `BlockUpdateRequest` | `NoteBlockRow` |
| DELETE | `/api/notes/:uuid/blocks/:blockUuid` | — | `{ ok: true }` |
| POST | `/api/notes/:uuid/blocks/reorder` | `BlockReorderRequest` | `{ ok: true; blocks: NoteBlockRow[] }` |

`:blockUuid` は `note_blocks.uuid` (TEXT)。 reorder の `order` も block UUID 配列。

### コメント

| method | path | req | res |
|---|---|---|---|
| GET | `/api/notes/:uuid/comment-sets` | `?owner_user_id=` | `{ items: CommentSetWithComments[] }` |
| POST | `/api/notes/:uuid/comment-sets` | `CommentSetCreateRequest` | `CommentSetRow` |
| GET | `/api/notes/:uuid/comment-sets/:setUuid` | — | `CommentSetWithComments` |
| DELETE | `/api/notes/:uuid/comment-sets/:setUuid` | — | `{ ok: true }` |
| POST | `/api/notes/:uuid/comment-sets/:setUuid/comments` | `CommentCreateRequest` | `CommentRow` |
| PATCH | `/api/notes/:uuid/comment-sets/:setUuid/comments/:commentUuid` | `CommentUpdateRequest` | `CommentRow` |
| DELETE | `/api/notes/:uuid/comment-sets/:setUuid/comments/:commentUuid` | — | `{ ok: true }` |

ローカル単独運用では 1 note に **自分の set 1 個**しか存在しない (`UNIQUE(note_id, owner_user_id)`)。 `POST .../comment-sets` は idempotent: 既存があればそれを返す。

### 拡張連携

口の定義は、上の `note.import.*` にある。ここには、前の版の型だけを残す。

#### 保存済 HTML の再パース (`/api/bookmarks/:id/reparse`)

extension は bookmark 保存時に rendered HTML を `html_path` にスナップショットしている。 後から server 側パーサ (`server/parsers/{chat,notion}.ts`) が強化された後でも、 同じスナップショットに対して再抽出を実行して note を作り直せる。

```ts
interface BookmarkReparseRequest {
  /** 省略時は bookmark.url から auto-detect (chatgpt/claude/gemini → 'chat'、 notion → 'notion') */
  kind?: 'chat' | 'notion';
  /** chat の場合の明示指定 (省略時は URL host から判定) */
  chat_source?: 'chatgpt' | 'claude' | 'gemini';
  /** 生成 note の先頭 quote ブロックに付ける任意メモ */
  memo?: string;
}

type BookmarkReparseResponse =
  | { ok: true; kind: 'chat'; source: 'chatgpt' | 'claude' | 'gemini';
      note: NoteRow; messages_saved: number; messages_count: number }
  | { ok: true; kind: 'notion'; note: NoteRow;
      blocks_inserted: number; page_id: string | null };
```

`/api/notes/from-chat` / `/api/notes/from-notion` と同じ `buildChatNote` / `buildNotionNote` ヘルパーで note を作るため、 生成結果は extension 経路と完全に同形 (`kind='chat'` または `'doc'`、 source_kind/source_ref/tags も同じ)。 再パース時は `external_chat_messages` への二重保存を **行わない** (= 初回 extension 取り込み時のみ書き込む)。

エラー:
- `400` URL から chat/notion を auto-detect できず `kind` も渡されていない
- `404` bookmark 行が無い / `html_path` 空 / ファイルが disk から消えている
- `422` パーサが messages / blocks を 1 件も抽出できない (= 保存 HTML が JS shell 状態で DOM が未レンダリングだった場合 等)

#### Notion 取り込み

```ts
type NotionExtractedBlock =
  | { kind: 'heading_1' | 'heading_2' | 'heading_3' | 'text' | 'quote' | 'todo'; text: string; checked?: boolean }
  | { kind: 'bullet_list' | 'numbered_list'; text: string; indent?: number }
  | { kind: 'code'; text: string; lang?: string }
  | { kind: 'divider' };

interface NoteFromNotionRequest {
  url: string;                                 // notion ページ URL
  page_id?: string | null;                     // notion 内部 ID (有効なら conv 用 source_ref)
  title: string;
  blocks: NotionExtractedBlock[];              // extension が DOM scrape したブロック列
  memo?: string;                               // ユーザ追加メモ (1 つ目の text ブロック前に挿入)
  also_bookmark?: boolean;                     // true なら同 URL を bookmark にも保存して embed する (default: false)
}

interface NoteFromNotionResponse {
  note: NoteRow;
  blocks_inserted: number;
  bookmark_id?: number | null;                 // also_bookmark 時に作成された bookmark の id
}
```

note は `kind='doc'` で作成 (= 通常ノート)、 `source_kind='notion'`、 `source_ref=page_id ?? url`。 `also_bookmark=true` の場合は note 末尾に `bookmark_embed` ブロックを 1 つ追加する (= 元 Notion ページへのリンクカード)。

### 型

```ts
interface NoteRow {
  id: string;            // UUID
  title: string;
  kind: NoteKind;
  tags_json: string | null;
  bookmark_id: number | null;
  bookmark_url: string | null;
  source_kind: string | null;
  source_ref: string | null;
  created_at: string;
  updated_at: string;
  owner_user_id: string | null;
  owner_user_name: string | null;
  shared_at: string | null;
  shared_origin: string | null;
}

interface NoteBlockRow {
  id: number;            // DB 内部 (join 用)
  uuid: string;          // portable UUID
  note_id: string;       // notes.id (UUID)
  position: number;
  block_type: NoteBlockType;
  text: string;
  data_json: string | null;
  created_at: string;
  updated_at: string;
}

interface CommentSetRow {
  id: string;            // UUID
  note_id: string;       // notes.id (UUID)
  owner_user_id: string | null;
  owner_user_name: string | null;
  created_at: string;
  updated_at: string;
  shared_at: string | null;
  shared_origin: string | null;
}

interface CommentRow {
  id: string;            // UUID
  set_id: string;        // CommentSetRow.id
  target_block_uuid: string | null;
  position: number;
  text: string;
  data_json: string | null;
  created_at: string;
  updated_at: string;
}

interface CommentSetWithComments extends CommentSetRow {
  comments: CommentRow[];
}

interface NoteCreateRequest {
  title?: string;
  kind?: NoteKind;
  tags?: string[];
  bookmark_id?: number | null;
  bookmark_url?: string | null;
  source_kind?: string | null;
  source_ref?: string | null;
  initial_blocks?: BlockCreateRequest[];
}

interface BlockCreateRequest {
  block_type: NoteBlockType;
  text?: string;
  data?: Record<string, unknown> | null;
  after_block_uuid?: string | null;
}

interface BlockReorderRequest {
  // note 配下のすべての block UUID を含む順序列
  order: string[];
}

interface CommentSetCreateRequest {
  owner_user_id?: string | null;        // NULL = ローカル自分
  owner_user_name?: string | null;
}

interface CommentCreateRequest {
  text: string;
  target_block_uuid?: string | null;
  data?: Record<string, unknown> | null;
}

interface CommentUpdateRequest {
  text?: string;
  target_block_uuid?: string | null;
  data?: Record<string, unknown> | null;
}
```

### バリデーション (既存 + 追加)
- `title` 200 文字、 タグ 32 文字 / 各 max 16 個
- `block_type` enum 外なら 400
- `text` 64KB / `data_json` 32KB
- `BlockReorderRequest.order` は note 配下のすべての block UUID を含む subset NG
- `CommentCreateRequest.text` 16KB / `target_block_uuid` 指定時はその block が存在すること
