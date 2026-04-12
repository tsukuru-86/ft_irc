#include "Server.hpp"
#include "IrcNumerics.hpp"

// ============================================================
// PING <token>
// ============================================================

void Server::_cmdPing(Client* client, const Message& msg)
{
    if (msg.getParam(0).empty())
    {
        _sendNumeric(client, ERR_NEEDMOREPARAMS, "PING :Not enough parameters");
        return;
    }
    _sendToClient(client->getFd(),
                  ":" + NAME + " PONG " + NAME + " :" + msg.getParam(0));
}

// ============================================================
// QUIT [:<reason>]
// ============================================================

void Server::_cmdQuit(Client* client, const Message& msg)
{
    int         fd     = client->getFd();
    std::string reason = msg.getParam(0);
    if (reason.empty())
        reason = "Client Quit";

    _sendToClient(fd, "ERROR :Closing Link: " + client->getHostname() +
                       " (" + reason + ")");
    _disconnectClient(fd, reason);
    // ※ client ポインタはここ以降無効
}
