🌐 ft_irc アーキテクチャおよびセキュリティ設計書
本ドキュメントは、C++98標準を用いたカスタムIRCサーバーの設計要件と、ペンテスター視点でのセキュリティ対策をまとめたものです 。

1. 通信基盤と多重化 (I/O Multiplexing) 📡

プロトコル仕様: クライアントとサーバー間の通信はTCP/IP (v4またはv6) を使用します 。

ノンブロッキングアーキテクチャ: サーバーはハングアップすることなく、複数のクライアントを同時に処理する必要があります 。すべてのI/O操作はノンブロッキングで行います 。MacOS環境では fcntl(fd, F_SETFL, O_NONBLOCK); のみ使用が許可されます。


多重化制御: 複数の接続に対する監視は、1つの poll() （または select, epoll, kqueue 等）で一括管理します。

🛡️ 【セキュリティ対策】DoS（サービス拒否）攻撃防御: 意図的にデータを送らない接続（Slowloris攻撃など）によるサーバーのフリーズを防ぐため、完全な非同期・ノンブロッキング処理を徹底します。

2. データ受信とパケット解析 📦

パケットの集約と再構築: nc コマンドなどから部分的なデータが送信された場合でも、正しくコマンドとして再構築するために、パケットをバッファに集約（集める）する必要があります 。


クラッシュの絶対防止: メモリ不足時を含め、いかなる状況でもプログラムがクラッシュしたり予期せず終了したりしてはなりません 。

🛡️ 【セキュリティ対策】異常入力によるリソース枯渇: 改行（\r\n）のない不完全なデータを強制解析して起こるセグメンテーション違反を防ぎます。また、数GBに及ぶ異常な長さの文字列を受信した際のメモリ枯渇（OOM）を防ぐため、バッファサイズに上限を設けます。

3. 認証とセッション管理 🔑

接続認証: クライアントは、サーバー起動時に指定されたパスワードを用いて認証を行う必要があります 。



識別子の管理: 認証後、ニックネームやユーザー名を設定してセッションを確立します 。既存ユーザーとのニックネーム重複を弾くことで、セッションハイジャックやなりすましを防ぎます。

🛡️ 【セキュリティ脅威】平文通信のリスク: IRCはプレーンテキストプロトコルであるため、ネットワーク経由でパスワードや会話が傍受されるリスクが仕様上存在することを開発者として認識しておきます。

4. チャンネルとメッセージルーティング 💬

メッセージ転送（フォワード）: クライアントからチャンネルへ送信されたすべてのメッセージは、そのチャンネルに参加している他のすべてのクライアントへ転送されなければなりません 。


データ構造の最適化: 外部ライブラリは禁止されているため 、C++標準ライブラリ（std::map など）を活用し、チャンネル名と参加ユーザー情報の紐付けをメモリ上で効率的に管理します。

5. 権限管理と状態遷移 👑

オペレーター権限: 一般ユーザーとオペレーターを明確に区別します 。


特権コマンド: オペレーター専用のコマンドとして、KICK（退出）、INVITE（招待）、TOPIC（トピック変更）、MODE（i, t, k, o, l の各フラグ変更）を実装します 。


🛡️ 【セキュリティ対策】特権昇格（Broken Access Control）の防止: MODE や KICK などのリクエストを処理する際、実行者がそのチャンネルのオペレーター権限を持っているか（認可）を必ず検証します。また、オペレーター切断時の権限消失（ゴーストチャンネル化）を防ぐ状態管理を行います。


---

## 実装ロードマップ（Phaseごとの進捗）

### Phase 1: サーバー基盤（完了）

実装内容:
- ソケット初期化（`socket` / `bind` / `listen`）
- `poll()` 1本で接続監視
- ノンブロッキング設定（`fcntl(fd, F_SETFL, O_NONBLOCK)`）
- クライアント接続/切断管理
- 受信バッファの行抽出（`\n` + `\r\n` 対応）

関数フロー:

```mermaid
flowchart TD
	A[main()] --> B[Server::Server()]
	B --> C[Server::_setupSocket()]
	C --> D[Server::run()]
	D --> E[poll() loop]
	E -->|new connection| F[Server::_acceptClient()]
	E -->|client readable| G[Server::_handleClient(fd)]
	G --> H[Client::appendRecvBuf()]
	H --> I[Client::extractLine()]
```

---

### Phase 2: 認証と登録（完了）

実装内容:
- `PASS`, `NICK`, `USER`
- 登録状態管理（未登録/登録済み）
- ニック検証と重複チェック
- Welcome numeric（`001`〜`004`）

関数フロー:

```mermaid
flowchart TD
	A[Server::_handleClient()] --> B[Server::_dispatchCommand()]
	B --> C{command}
	C -->|PASS| D[Server::_cmdPass()]
	C -->|NICK| E[Server::_cmdNick()]
	C -->|USER| F[Server::_cmdUser()]
	D --> G[Server::_checkRegistration()]
	E --> G
	F --> G
	G -->|ready| H[Server::_sendWelcome()]
	H --> I[Server::_sendNumeric(001-004)]
```

---

### Phase 3: メッセージング（完了）

実装内容:
- `PRIVMSG`, `NOTICE`（ユーザー宛）
- `PING`, `QUIT`
- 未登録ユーザーへの制限（`451`）

関数フロー:

```mermaid
flowchart TD
	A[Server::_dispatchCommand()] --> B{registered?}
	B -->|no| C[ERR_NOTREGISTERED 451]
	B -->|yes PRIVMSG/NOTICE| D[Server::_cmdPrivmsg/_cmdNotice]
	D --> E[handleMessage()]
	E --> F[Server::_findClientByNick()]
	F -->|found| G[Server::_sendToClient()]
	F -->|not found| H[ERR_NOSUCHNICK 401]
```

---

### Phase 4: チャンネル基本機能（完了）

実装内容:
- `Channel` クラス導入
- `JOIN`, `PART`, `TOPIC`
- `PRIVMSG #channel` のブロードキャスト
- `353` / `366`（NAMES相当）
- 空チャンネルの自動削除

関数フロー:

```mermaid
flowchart TD
	A[JOIN #channel] --> B[Server::_cmdJoin()]
	B --> C[Server::_getOrCreateChannel()]
	C --> D[Channel::addMember()]
	D --> E[Server::_broadcastToChannel(JOIN)]
	E --> F[Server::_sendNumeric(331/332, 353, 366)]

	G[PRIVMSG #channel :text] --> H[Server::_cmdPrivmsg()]
	H --> I[Server::_findChannel()]
	I --> J[Server::_broadcastToChannel(PRIVMSG)]

	K[PART #channel] --> L[Server::_cmdPart()]
	L --> M[Channel::removeMember()]
	M --> N{memberCount == 0}
	N -->|yes| O[delete Channel]
```

	---

	### Phase 5: オペレーター機能（完了）

	実装内容:
	- `KICK`
	- `INVITE`
	- `MODE`（`+i`, `+t`, `+k`, `+o`, `+l` / `-i`, `-t`, `-k`, `-o`, `-l`）
	- `JOIN` 時のモード制限適用（invite-only / key / user limit）
	- オペレーター権限チェック（`482`）

	#### コマンドのパラメータ説明

	##### `MODE #channel [modestring [mode-params...]]`

	- `#channel`
		- 対象チャンネル名（例: `#test`）
	- `modestring`
		- `+` / `-` とモード文字の組み合わせ（例: `+it`, `+k`, `-l`, `+o`）
	- `mode-params...`
		- モードによって必要な追加引数

	対応モード:

	- `+i` / `-i`
		- 招待制限を有効/無効
		- 追加引数なし
	- `+t` / `-t`
		- トピック変更をオペレーター限定/解除
		- 追加引数なし
	- `+k <key>` / `-k`
		- チャンネルキー設定/解除
		- `+k` は `<key>` 必須
		- `-k` は引数なし
	- `+o <nick>` / `-o <nick>`
		- 指定ユーザーへオペレーター権限付与/剥奪
		- `<nick>` 必須
	- `+l <limit>` / `-l`
		- 参加人数上限設定/解除
		- `+l` は `<limit>` 必須（正の整数）
		- `-l` は引数なし

	例:

	- `MODE #test +i`
	- `MODE #test +k key42`
	- `MODE #test +l 10`
	- `MODE #test +o bob`
	- `MODE #test -k`
	- `MODE #test -l`

	##### `JOIN #channel [key]`

	- `#channel`
		- 参加するチャンネル名
	- `[key]`
		- `+k` が有効なチャンネルで必須

	モード制限との関係:

	- `+i` 有効時: 招待済みユーザーのみ参加可能
	- `+k` 有効時: 正しい `key` が必要
	- `+l` 有効時: 上限人数に達していると参加不可

	##### `PRIVMSG <target> :<text>`

	- `<target>`
		- ユーザー宛: `nick`
		- チャンネル宛: `#channel`
	- `:<text>`
		- メッセージ本文（`:` 以降はスペースを含めて1つの引数）

	例:

	- `PRIVMSG bob :hello`
	- `PRIVMSG #test :hello everyone`

	##### `NOTICE <target> :<text>`

	- パラメータ形式は `PRIVMSG` と同じ
	- 実装上の違い:
		- `NOTICE` はエラーリプライを返さない（IRC慣例）

	##### `PING :<token>`

	- `:<token>`
		- クライアント/サーバー間の疎通確認用トークン
	- 期待応答:
		- `PONG` が返る

	例:

	- `PING :hello`

	##### `QUIT [:<reason>]`

	- `[:<reason>]`（任意）
		- 切断理由
		- 省略時はデフォルト理由を使用

	例:

	- `QUIT :bye`
	- `QUIT`

	関数フロー:

	```mermaid
	flowchart TD
			A[MODE #ch +/-flags] --> B[Server::_cmdMode()]
			B --> C{is channel op?}
			C -->|no| D[ERR_CHANOPRIVSNEEDED 482]
			C -->|yes| E[Channel::setMode / addOperator / removeOperator]
			E --> F[Server::_broadcastToChannel(MODE)]

			G[INVITE nick #ch] --> H[Server::_cmdInvite()]
			H --> I[Channel::addInvited()]
			I --> J[RPL_INVITING 341]

			K[KICK #ch nick] --> L[Server::_cmdKick()]
			L --> M[Channel::removeMember()]
			M --> N[Server::_broadcastToChannel(KICK)]
	```

	---

	### Phase 6: 仕上げ（完了）

	実装内容:
	- 送信キュー導入（部分送信対応）
		- `Client::_sendBuf`
		- `Server::_flushClientSend()`
		- `poll()` の `POLLOUT` 監視連動
	- 受信・送信バッファ上限追加
		- `MAX_RECV_BUFFER_SIZE = 64KB`
		- `MAX_SEND_BUFFER_SIZE = 256KB`
	- 1行長上限追加
		- `MAX_LINE_LENGTH = 512`
	- クライアント切断時のチャンネル整合性維持
		- メンバー削除
		- 空チャンネル削除
		- オペレーター不在時の昇格

	関数フロー:

	```mermaid
	flowchart TD
			A[Server::_sendToClient()] --> B[Client::appendSendBuf()]
			B --> C[Server::_flushClientSend()]
			C --> D{send 完了?}
			D -->|no| E[set POLLOUT]
			D -->|yes| F[clear POLLOUT]

			G[Server::_handleClient()] --> H[appendRecvBuf]
			H --> I{recv buf > 64KB?}
			I -->|yes| J[disconnect]
			I -->|no| K[extractLine]
			K --> L{line > 512?}
			L -->|yes| M[error reply]
			L -->|no| N[dispatchCommand]
	```

---

## 現在の全体フロー（受信→解析→ディスパッチ）

```mermaid
flowchart LR
	A[Client TCP Input] --> B[Server::_handleClient(fd)]
	B --> C[Client::_recvBuf]
	C --> D[Client::extractLine()]
	D --> E[Message(raw line)]
	E --> F[Server::_dispatchCommand()]
	F --> G1[Auth Commands]
	F --> G2[Messaging Commands]
	F --> G3[Channel Commands]
	G1 --> H[Numeric Reply / State Update]
	G2 --> H
	G3 --> H
	H --> I[Server::_sendToClient()]
```

---

## 動作確認コマンド（抜粋）

サーバー起動:

```bash
./ircserv 6667 secret
```

クライアント接続（複数ターミナル）:

```bash
nc 127.0.0.1 6667
```

alice:

```text
PASS secret
NICK alice
USER alice 0 * :Alice
JOIN #test
MODE #test +i
MODE #test +k key42
MODE #test +l 2
INVITE bob #test
```

bob:

```text
PASS secret
NICK bob
USER bob 0 * :Bob
JOIN #test key42
PRIVMSG #test :hello
```

権限エラー確認（bobがopでない場合）:

```text
MODE #test +t
KICK #test alice :bye
```

期待: `482` を返す。

---

## 今後の残作業（提出前）

- READMEを課題要件に合わせて英語化
- 追加エッジケース試験（大量接続/大量送信）
- 評価用チェックリスト整備

