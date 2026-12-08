#include "domain.h"
#include "storage.h"
#include "http.h"

#include <boost/asio/ip/tcp.hpp>
#include <boost/beast/core.hpp>
#include <boost/beast/http.hpp>

#include <cstdlib>
#include <iostream>
#include <thread>

static void do_session(boost::asio::ip::tcp::socket socket, RepairHttpController& controller) {
    try {
        boost::beast::flat_buffer buffer;
        while (true) {
            boost::beast::http::request<boost::beast::http::string_body> req;
            boost::beast::http::read(socket, buffer, req);
            auto res = controller.handle(std::move(req));
            boost::beast::http::write(socket, res);
            if (!res.keep_alive())
                break;
        }
    } catch (...) {}
}

int main(int argc, char* argv[]) {
    try {
        RepairService service;
        JsonFileStorage storage("repair_data.json");

        if (storage.load(service))
            std::cout << "State loaded from repair_data.json\n";
        else
            std::cout << "No saved state, starting empty\n";

        RepairHttpController controller(service, storage);

        unsigned short port = 8080;
        if (argc > 1) port = static_cast<unsigned short>(std::atoi(argv[1]));

        boost::asio::io_context ioc{1};
        boost::asio::ip::tcp::acceptor acceptor{ioc, {boost::asio::ip::tcp::v4(), port}};
        std::cout << "Repair service (Stage 1) listening on port " << port << "\n";

        while (true) {
            boost::asio::ip::tcp::socket socket{ioc};
            acceptor.accept(socket);
            std::thread{&do_session, std::move(socket), std::ref(controller)}.detach();
        }
    }
    catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << "\n";
        return 1;
    }
    return 0;
}