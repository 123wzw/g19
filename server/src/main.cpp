#include "../include/Server.hpp"
#include "../include/Database.hpp"
#include <iostream>
#include <boost/asio.hpp>

int main(int argc, char* argv[]) {
    try {
        short port = 8080;
        if (argc > 1) {
            port = static_cast<short>(std::atoi(argv[1]));
        }

        std::string db_path = "../db/game_stats.db";
        if (argc > 2) {
            db_path = argv[2];
        }

        if (!Database::instance().init(db_path)) {
            std::cerr << "Failed to initialize database" << std::endl;
            return 1;
        }

        boost::asio::io_context io_context;
        Server server(io_context, port);

        std::cout << "Tank Battle Server started on port " << port << std::endl;
        std::cout << "Database: " << db_path << std::endl;
        std::cout << "Press Ctrl+C to stop" << std::endl;

        io_context.run();
    } catch (const std::exception& e) {
        std::cerr << "Exception: " << e.what() << std::endl;
    }

    Database::instance().close();
    return 0;
}
