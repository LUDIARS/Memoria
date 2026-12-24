// Domain: http-api
#include "settings/setup_docs.hpp"

#include <algorithm>
#include <iterator>

namespace memoria::server::settings {

using portus::Json;

namespace {

struct Doc {
	const char* key;
	const char* title;
	const char* body;	//Markdown
};

constexpr Doc kDocs[] = {
	{ "tailscale", "Tailscale を使用した VPN 構築方法", R"doc(# Tailscale を使用した VPN 構築方法

1. Memoria を動かす PC と、接続したい端末に Tailscale をインストールします。
2. すべて同じ tailnet にログインします。
3. Memoria 側の PC で `tailscale ip -4` を実行し、Tailscale IP を確認します。
4. 端末側から `http://<tailscale-ip>:5180` を開きます。
5. OwnTracks や Legatus を使う場合も、接続先はこの Tailscale IP にします。
6. 外部公開が必要ない場合は、インターネットへ直接公開しないでください。)doc" },
	{ "cloudflare", "Cloudflare Tunnel を使用した公開方法", R"doc(# Cloudflare Tunnel を使用した公開方法

1. Memoria を動かす PC に `cloudflared` をインストールします。
2. `cloudflared tunnel login` を実行し、Tunnel を作成します。
3. 公開ホスト名の転送先を `http://localhost:5180` に設定します。
4. 個人データを扱うため、Cloudflare Access などで認証を必ず設定します。
5. tailnet 外のネットワークから Web UI と `/share` が動くことを確認します。
6. 認証なしで Memoria を直接公開しないでください。)doc" },
	{ "sharing", "シェアするための設定", R"doc(# シェアするための設定

1. Tabulaの記事も表示をONにすると、共有ページを追加取得します。
2. AI記事やブックマークのTabulaに登録から文書を登録できます。
3. 共有する文書はTabulaで公開範囲を設定します。
4. タスクのActioシェアは設定のプライバシー / 表示から許可します。)doc" },
	{ "mcp", "MCPサーバの設定方法", R"doc(# MCPサーバの設定方法

## 概要
Memoria MCP サーバ (mcp-server/index.js) を使うと、Claude Desktop や Claude Code からブックマーク検索・タスク操作・辞書参照などを直接呼び出せます。

## 依存インストール
```
cd mcp-server && npm install
```

## MEMORIA_URL の設定
環境変数 MEMORIA_URL で Memoria サーバの URL を指定します。
- デフォルト: http://localhost:5180
- Tailscale 経由の場合: http://<tailscale-ip>:5180
- Cloudflare Tunnel 経由の場合: https://<your-tunnel-host>

## Claude Desktop の設定
%APPDATA%\Claude\claude_desktop_config.json (Windows) または
~/Library/Application Support/Claude/claude_desktop_config.json (Mac) に以下を追加:

{
  "mcpServers": {
    "memoria": {
      "command": "node",
      "args": ["C:/path/to/Memoria/mcp-server/index.js"],
      "env": { "MEMORIA_URL": "http://localhost:5180" }
    }
  }
}

## Claude Code の設定
.claude/settings.json または ~/.claude/settings.json に以下を追加:

{
  "mcpServers": {
    "memoria": {
      "command": "node",
      "args": ["/path/to/Memoria/mcp-server/index.js"],
      "env": { "MEMORIA_URL": "http://localhost:5180" }
    }
  }
}

## 動作確認
Claude に以下を試してください:
- add_task でタスクを追加
- list_tasks でタスク一覧を取得
- search_bookmarks でブックマーク検索
- list_diary_entries で日記一覧を取得)doc" },
	{ "packetmon", "🛡 パケット監視の起動方法", R"doc(# 🛡 パケット監視の起動方法

Memoria の「🛡 パケット監視」タブは、 ローカル PC で走っている外部ツール tools/PacketMonitor が書いている raw.tsv を読んで表示します。 capture 自体は Memoria では起こしません — 先にこの手順で外部 tshark を起動してください。

## 前提

- Windows 10 / 11
- Wireshark + Npcap (winget で `WiresharkFoundation.Wireshark` を install)
- PowerShell 5.1+ (Windows 標準)

スクリプト一式は `E:\Document\Ars\PacketMonitor\` に置いてあります。 他のパスにある場合は環境変数 `MEMORIA_PACKETMON_LOG_ROOT` で logs ディレクトリを指してください。

## 1. 監視開始 (アダプタ別)

```
powershell -File "E:\Document\Ars\PacketMonitor\start-monitor.ps1"
```

IPv4 が振られているアダプタごとに tshark を 1 プロセス spawn し、 `logs\<adapter>\raw.tsv` に 1 パケット 1 行で TSV を append します。 出力フィールドは:

- `frame.time_epoch` / `_ws.col.Protocol`
- `ip.src` / `ip.dst` / `tcp.srcport` / `tcp.dstport` / `udp.srcport` / `udp.dstport`
- `tls.handshake.extensions_server_name` (= TLS SNI = どこへ繋ぐ宣言)
- `http.host` (= 平文 HTTP の Host ヘッダ)
- `dns.qry.name` (= DNS query 名)

## 2. Memoria 側の表示

Memoria のメインタブ「🛡 パケット監視」 を開くと、 アダプタごとに OUTBOUND (どこへ・何を渡しているか) と INBOUND (どこから来ているか、 逆引きあり) のサマリが出ます。 期間 / 上位件数 / 逆引き ON/OFF は画面上部で切替。

## 3. 監視停止

```
powershell -File "E:\Document\Ars\PacketMonitor\stop-monitor.ps1"
```

pid ファイル (`logs\.monitor-state.json`) を読んで該当 tshark プロセスだけ停止します。

## 4. プロセス紐付け (任意・Sysmon)

パケットだけでは「どのプロセスが」 は取れません。 PID × 接続先まで欲しい時は Sysmon を入れます:

```
winget install --id Microsoft.Sysinternals.Sysmon --exact --accept-package-agreements --accept-source-agreements
powershell -Command "Start-Process sysmon -ArgumentList '-accepteula','-i','E:\Document\Ars\PacketMonitor\sysmon-config.xml' -Verb RunAs -Wait"
```

config は NetworkConnect (Event 3) + DnsQuery (Event 22) のみを拾う最小構成です。 集計は:

```
powershell -File "E:\Document\Ars\PacketMonitor\sysmon-tail.ps1" -SinceMinutes 5 -TopN 20
```

## 5. 環境変数 (override)

- `MEMORIA_PACKETMON_LOG_ROOT` — logs root を別パスに置く場合に指定。 未設定なら `E:\Document\Ars\PacketMonitor\logs` → `%USERPROFILE%\Document\Ars\PacketMonitor\logs` の順に探します。

## 注意

- Memoria は raw.tsv を「読むだけ」 で、 個人データの DB 保存はしません。
- 同時書込み中のファイルを読むので、 開いた直後のサマリは「直近 32 MiB」 だけを対象にしています (= 巨大化したログでも応答時間を保つため)。
- Tailscale (wintun) や vEthernet (Hyper-V vSwitch) は Npcap で見えないため、 アダプタ列挙には出ません。 物理 NIC を通る WireGuard UDP として観測できます。)doc" },
};

}

Json setup_doc_list() {
	Json docs = Json::array();
	for (const Doc& doc : kDocs) docs.push_back(Json::object({ { "key", doc.key }, { "title", doc.title } }));
	return Json::object({ { "docs", std::move(docs) } });
}

std::optional<Json> setup_doc(std::string_view key) {
	const auto* found = std::find_if(std::begin(kDocs), std::end(kDocs), [&](const Doc& doc) { return doc.key == key; });
	if (found == std::end(kDocs)) return std::nullopt;
	return Json::object({ { "key", found->key }, { "title", found->title }, { "body", found->body } });
}

}
