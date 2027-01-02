# Discord (`settings-discord`)

<!-- node ui/tools/build.mjs が作る。手で直さない -->

開く所: `#settings-discord`

必須パーツ:

- `setting-discord`: Discord の発言から、何を残し、何をさせるかを決めます。

## 読む

### `setting-discord.get`

Discord Bot の設定。段は `read`。使うパーツ: `setting-discord`

今の口: `GET /api/discord/config`

渡す物は無い。

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `config.aiProcess` | 真偽 | 必ず |
| `config.announce` | 真偽 | 必ず |
| `config.autoBookmark` | 真偽 | 必ず |
| `config.autoMeal` | 真偽 | 必ず |
| `config.autoMemo` | 真偽 | 必ず |
| `config.autoRecommend` | 真偽 | 必ず |
| `config.autoTask` | 真偽 | 必ず |
| `config.captureMessage` | 真偽 | 必ず |
| `config.capturePresence` | 真偽 | 必ず |
| `config.captureReaction` | 真偽 | 必ず |
| `config.captureVoice` | 真偽 | 必ず |
| `config.enabled` | 真偽 | 必ず |
| `config.guildId` | 文字 | 必ず |
| `config.mentionNotify` | 真偽 | 必ず |
| `config.selfUserId` | 文字 | 必ず |
| `ready` | 真偽 | 必ず |
| `reason` | 文字 | 必ず |
| `token_set` | 真偽 | 必ず |

reason は disabled、Bot token 未設定、self_user_id 未設定、guild_id 未設定 のどれか。動かせる時は空。

## 行う

### `setting-discord.save`

Discord Bot の設定を保存する。段は `human`。行う前に確かめる。使うパーツ: `setting-discord`

今の口: `PATCH /api/discord/config`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `enabled` | 真偽 | 任意 | 入力欄「Discord Bot を動かす」 |
| `selfUserId` | 文字 | 任意 | 入力欄「自分のユーザー ID」 |
| `guildId` | 文字 | 任意 | 入力欄「使うサーバーの ID」 |
| `captureMessage` | 真偽 | 任意 | 入力欄「発言の本文を記録する」 |
| `capturePresence` | 真偽 | 任意 | 入力欄「オンラインの様子と、している事を記録する」 |
| `captureVoice` | 真偽 | 任意 | 入力欄「ボイスの出入りを記録する」 |
| `captureReaction` | 真偽 | 任意 | 入力欄「リアクションを記録する」 |
| `aiProcess` | 真偽 | 任意 | 入力欄「発言の意図を AI で見分けて、自動で処理する」 |
| `mentionNotify` | 真偽 | 任意 | 入力欄「知らせる時に、自分をメンションする」 |
| `announce` | 真偽 | 任意 | 入力欄「知らせを #announce に投稿する」 |
| `autoTask` | 真偽 | 任意 | 入力欄「発言からタスクを登録する」 |
| `autoMemo` | 真偽 | 任意 | 入力欄「発言からメモを登録する」 |
| `autoBookmark` | 真偽 | 任意 | 入力欄「発言の中のページをブックマークに入れる」 |
| `autoMeal` | 真偽 | 任意 | 入力欄「画像から食事を登録する」 |
| `autoRecommend` | 真偽 | 任意 | 入力欄「/recommend でおすすめを返す」 |

答えの中身は使わない。行えたかどうかだけを見る。

鍵はここでは送らない。送らなければ、前の鍵が残る。入切は、Memoria を起動し直すと効く。

## 移る先

`/ui/settings/discord`
