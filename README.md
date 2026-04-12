*This project has been created as part of the 42 curriculum by fmiyamoto.*

## Description

**ft_irc** is a custom IRC (Internet Relay Chat) server implemented in C++98. It handles multiple concurrent client connections using non-blocking I/O with `poll()`, and implements the core subset of the IRC protocol required by the 42 project specification.

### Supported Features

- Client authentication via connection password (`PASS`, `NICK`, `USER`)
- Private messaging between users (`PRIVMSG`, `NOTICE`)
- Channel operations (`JOIN`, `PART`, `TOPIC`)
- Channel operator privileges with dedicated commands:
  - `KICK` - Eject a client from a channel
  - `INVITE` - Invite a client to a channel
  - `TOPIC` - Change or view the channel topic
  - `MODE` - Change channel modes (`i`, `t`, `k`, `o`, `l`)
- Partial data handling (packet aggregation and reconstruction)
- Non-blocking send queue with `POLLOUT` support
- Buffer overflow protection (receive: 64KB, send: 256KB, line: 512 bytes)
- Graceful signal handling (`SIGINT`, `SIGTERM`)

### Reference Client

This server has been tested with **irssi** as the reference IRC client.

## Instructions

### Requirements

- A C++ compiler supporting C++98 (e.g., `c++`, `g++`, `clang++`)
- macOS or Linux

### Build

```bash
make        # Build the server
make clean  # Remove object files
make fclean # Remove object files and the executable
make re     # Rebuild from scratch
```

### Run

```bash
./ircserv <port> <password>
```

- `port`: The port number to listen on (1-65535)
- `password`: The connection password required by clients

### Example

Start the server:

```bash
./ircserv 6667 mypassword
```

Connect with irssi:

```bash
irssi -c 127.0.0.1 -p 6667 -w mypassword
```

Connect with nc (for testing):

```bash
nc -C 127.0.0.1 6667
PASS mypassword
NICK alice
USER alice 0 * :Alice
JOIN #test
PRIVMSG #test :hello everyone
```

## Resources

### References

- [RFC 1459 - Internet Relay Chat Protocol](https://datatracker.ietf.org/doc/html/rfc1459)
- [RFC 2812 - Internet Relay Chat: Client Protocol](https://datatracker.ietf.org/doc/html/rfc2812)
- [Modern IRC Client Protocol](https://modern.ircdocs.horse/)
- [irssi - Terminal IRC Client](https://irssi.org/)

### AI Usage

AI tools (Claude) were used during development for the following tasks:

- **Architecture review**: Reviewing the overall server design and identifying potential issues before submission.
- **Protocol compliance**: Verifying IRC numeric reply codes and command behavior against RFC specifications.
- **Bug detection**: Identifying missing features such as NICK broadcast to channel members, QUIT notifications, and signal handler safety issues.
- **Documentation**: Assisting with structuring the README and requirements documentation.

All AI-generated suggestions were reviewed, understood, and adapted by the developer before integration. The core implementation was written by the developer.
