# C++ 移行の引き継ぎ

続きをやる人が最初に読む。計画は [cpp-port.md](cpp-port.md)、元の一覧は [cpp-port-inventory.md](cpp-port-inventory.md)。
段を 1 つ終えるたびに、この文書を今の状態に直す。

## いまの状態

| 段 | 状態 |
|---|---|
| 位置情報の常駐 (`memoria-owntracks`) | 済 (PR #2)。Windows の実機確認だけ残る |
| A0 土台 | **済**: Portus / Lapilli / Lorica を submodule に、C++23、SQLite を Node 版と同じ実体に、CI (`native.yml`) |
| A1 DB | **済**: `native/server/src/db/` と `memoria-server migrate --data <dir>`。CI (`parity.yml`) が Node 版の作る DB と見比べる |
| A2 骨組み | **済**: `memoria-server` が起動し、健康確認・失敗の記録・画面のファイルに答える。`native/parity/http.mjs` が両方の応答を比べる |
| B1 | 次にやる |
| B2 以降 | 未着手 |

## 決まり

- 1 段 = 1 PR。CI が全部緑なら main に入れる (K.M. 2026-12-24「PRはCi通ったならマージして良い」「mainマージは全て許可する」)。
  本番の切り替え・本社PCの操作・本番データの移行・Node 版の削除は、別に K.M. の返事をもらう
- Node 版の動きを正解にする。わざと変えた所は下の「Node 版との差」に書く
- 公開リポなので、秘密・個人の情報・直していない弱点の説明は書かない

## 手元で回す

```sh
git submodule update --init lib/portus lib/lapilli lib/lorica
sudo apt-get install -y ninja-build libssl-dev mosquitto mosquitto-clients
cmake -S native -B native/build -G Ninja -DCMAKE_BUILD_TYPE=Debug -DMEMORIA_NATIVE_WARNINGS_AS_ERRORS=ON
cmake --build native/build && ctest --test-dir native/build --output-on-failure
```

Node 版を手元で動かすには `server/` で `npm ci` する。`@ludiars/blackbox` は GitHub Packages の認証が要る。
認証が無い所では、その 1 つだけを外して入れ、`lib/lapilli/packages/blackbox` のソースを
`node_modules/@ludiars/blackbox` へ束ねて置けば動く (手元の確認だけに使い、コミットしない)。

## 段の進め方 (A2 から先)

1. `native/server/src/<領域>/` に、DB の読み書き (`store`)・処理・経路 (`routes`) を分けて書く。DB は `db::SharedDatabase::with()` の中だけで触り、
   鍵を持ったまま通信や LLM を待たない
2. `app.cpp` の表へ、Node 版の登録の順に足す
3. `native/parity/cases/<領域>.mjs` に、始めの行 (`seed`) と送る要求を書く。応答と、終わりの DB の全部の行が比べられる
   (`node native/parity/http.mjs --native native/build/server/memoria-server <領域>`)
4. まだ移していない常駐処理が書く行は `lib/compare.mjs` の `NOT_PORTED` にある。その段で消す

## Node 版との差 (わざと変えたもの)

(`memoria-owntracks` の差は `native/README.md`)

- HTTP: Node 版では、LLM 使用量の受け口より後ろに登録した全経路 (健康確認と画面のファイルも) が「同じ端末からだけ」の条件を負い、
  `cache-control: no-store` が付く。C++ 版は `http::same_machine_only()` で同じにした。新しい経路を足すときは `app.cpp` の並びを Node 版と揃える
- HTTP: 画面のファイルは `public/` の直下だけを配る (Node 版は `public/src/*.ts` も出す)。GET と HEAD だけに答える (Node 版は POST などにも返す)。
  満たせない Range は 416 (Node 版は 500)
- HTTP: アクセスログは Portus の 1 行 (`access method=… path=… status=…`)。Node 版の `[http] {json}` の形はやめた
- HTTP: `/api/metrics/memory` は `rss` だけを返す (JS のヒープが無い)。読む側の Excubitor は、無い項目を空として扱う
- DB: LINE の中継の 3 表 (`line_relay_*`) は、Node 版では初めて使うときに作られる。C++ 版は起動時に作る
- DB: 次の 3 つは中身を伴う移行なので、その機能の段で移す。日記の大きな列をファイルへ出す (C4)、在宅のトリガーの直し (C8)、
  Actio のタスク番号の表 `actio_task_ids` (D1)
- DB: `word_clouds.origin_bookmark_id`・`transit_rides.gps_end_id`・`tasks.due_at` が無いほど古い DB は、Node 版でも起動できない
  (列を足す前に索引を作ろうとする)。C++ 版も直していない
