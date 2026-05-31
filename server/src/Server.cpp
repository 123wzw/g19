#include "../include/Server.hpp"
#include <iostream>

Server::Server(boost::asio::io_context& io_context, short port)
    : acceptor_(io_context, tcp::endpoint(tcp::v4(), port)),
      io_context_(io_context) {
    std::cout << "Server listening on port " << port << std::endl;
    do_accept();
}

void Server::do_accept() {
    acceptor_.async_accept(
        [this](boost::system::error_code ec, tcp::socket socket) {
            if (!ec) {
                std::cout << "New client connected" << std::endl;
                auto player_socket = std::make_shared<tcp::socket>(std::move(socket));
                auto player = std::make_shared<Player>(player_socket);
                player->set_id("PLAYER_" + std::to_string(next_player_id_++));
                player->start();
            }
            do_accept();
        });
}
