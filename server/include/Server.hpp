#pragma once
#include <memory>
#include <boost/asio.hpp>
#include "Player.hpp"

using boost::asio::ip::tcp;

class Server {
public:
    Server(boost::asio::io_context& io_context, short port);

private:
    void do_accept();

    tcp::acceptor acceptor_;
    boost::asio::io_context& io_context_;
    int next_player_id_ = 1;
};
