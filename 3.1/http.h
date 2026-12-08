#pragma once
#include "domain.h"

#include <boost/beast/core.hpp>
#include <boost/beast/http.hpp>
#include <boost/asio/ip/tcp.hpp>
#include <boost/json.hpp>

#include <mutex>
#include <string>
#include <stdexcept>

class RepairHttpController {
public:
    RepairHttpController(RepairService& service, IStorage& storage): service_(service), storage_(storage) {}

    boost::beast::http::response<boost::beast::http::string_body> handle(boost::beast::http::request<boost::beast::http::string_body>&& req) {
        std::lock_guard<std::mutex> lock(mtx_);

        boost::beast::http::response<boost::beast::http::string_body> res;
        res.version(req.version());
        res.set(boost::beast::http::field::server, "RepairAPI");
        res.set(boost::beast::http::field::content_type, "application/json");
        res.keep_alive(req.keep_alive());

        const auto method = req.method();
        const std::string target(req.target());

        try {
            if (target == "/clients" || target.rfind("/clients/", 0) == 0) {
                handle_clients(target, method, req.body(), res);
            }
            else if (target == "/masters" || target.rfind("/masters/", 0) == 0) {
                handle_masters(target, method, req.body(), res);
            }
            else if (target == "/requests" || target.rfind("/requests/", 0) == 0) {
                handle_requests(target, method, req.body(), res);
            }
            else {
                set_error(res, boost::beast::http::status::not_found, "not found");
            }
        }
        catch (const NotFoundError& e) {
            set_error(res, boost::beast::http::status::not_found, e.what());
        }
        catch (const std::invalid_argument& e) {
            set_error(res, boost::beast::http::status::bad_request, e.what());
        }
        catch (const boost::system::system_error& e) {
            set_error(res, boost::beast::http::status::bad_request,
                      std::string("invalid json: ") + e.what());
        }
        catch (const std::runtime_error& e) {
            set_error(res, boost::beast::http::status::bad_request, e.what());
        }
        catch (const std::exception& e) {
            set_error(res, boost::beast::http::status::bad_request, e.what());
        }

        res.prepare_payload();
        return res;
    }

private:
    void handle_clients(const std::string& target,boost::beast::http::verb method,const std::string& body_str,boost::beast::http::response<boost::beast::http::string_body>& res) {
        if (target == "/clients") {
            if (method == boost::beast::http::verb::get) {
                boost::json::array arr;
                for (const auto& c : service_.list_clients()) {
                    arr.push_back(serialize_client(c));
                }
                res.result(boost::beast::http::status::ok);
                res.body() = boost::json::serialize(arr);
            }
            else if (method == boost::beast::http::verb::post) {
                const std::string name = parse_name_field(body_str);
                const int id = service_.create_client(name);
                persist();
                set_created_id(res, id);
            }
            else {
                set_error(res, boost::beast::http::status::method_not_allowed, "method not allowed");
            }
            return;
        }

        const int id = parse_id(target.substr(9));
        if (method == boost::beast::http::verb::get) {
            const Client* c = service_.get_client(id);
            if (c == nullptr) {
                set_error(res, boost::beast::http::status::not_found, "client not found");
            } else {
                res.result(boost::beast::http::status::ok);
                res.body() = boost::json::serialize(serialize_client(*c));
            }
        }
        else if (method == boost::beast::http::verb::put) {
            const std::string name = parse_name_field(body_str);
            service_.update_client(id, name);
            persist();
            set_status_ok(res, "updated");
        }
        else if (method == boost::beast::http::verb::delete_) {
            service_.delete_client(id);
            persist();
            set_status_ok(res, "deleted");
        }
        else {
            set_error(res, boost::beast::http::status::method_not_allowed, "method not allowed");
        }
    }

    void handle_masters(const std::string& target,boost::beast::http::verb method,const std::string& body_str,boost::beast::http::response<boost::beast::http::string_body>& res) {
        if (target == "/masters") {
            if (method == boost::beast::http::verb::get) {
                boost::json::array arr;
                for (const auto& m : service_.list_masters()) {
                    arr.push_back(serialize_master(m));
                }
                res.result(boost::beast::http::status::ok);
                res.body() = boost::json::serialize(arr);
            }
            else if (method == boost::beast::http::verb::post) {
                const std::string name = parse_name_field(body_str);
                const int id = service_.create_master(name);
                persist();
                set_created_id(res, id);
            }
            else {
                set_error(res, boost::beast::http::status::method_not_allowed, "method not allowed");
            }
            return;
        }

        const int id = parse_id(target.substr(9));
        if (method == boost::beast::http::verb::get) {
            const Master* m = service_.get_master(id);
            if (m == nullptr) {
                set_error(res, boost::beast::http::status::not_found, "master not found");
            } else {
                res.result(boost::beast::http::status::ok);
                res.body() = boost::json::serialize(serialize_master(*m));
            }
        }
        else if (method == boost::beast::http::verb::put) {
            const std::string name = parse_name_field(body_str);
            service_.update_master(id, name);
            persist();
            set_status_ok(res, "updated");
        }
        else if (method == boost::beast::http::verb::delete_) {
            service_.delete_master(id);
            persist();
            set_status_ok(res, "deleted");
        }
        else {
            set_error(res, boost::beast::http::status::method_not_allowed, "method not allowed");
        }
    }

    void handle_requests(const std::string& target,boost::beast::http::verb method,const std::string& body_str,boost::beast::http::response<boost::beast::http::string_body>& res) {
        if (target == "/requests") {
            if (method == boost::beast::http::verb::get) {
                boost::json::array arr;
                for (const auto& r : service_.list_requests()) {
                    arr.push_back(serialize_request(r));
                }
                res.result(boost::beast::http::status::ok);
                res.body() = boost::json::serialize(arr);
            }
            else if (method == boost::beast::http::verb::post) {
                const auto body = boost::json::parse(body_str);
                const auto& obj = body.as_object();
                const int client_id = static_cast<int>(obj.at("client_id").as_int64());
                const std::string desc = std::string(obj.at("description").as_string());
                const int id = service_.create_request(client_id, desc);
                persist();
                set_created_id(res, id);
            }
            else {
                set_error(res, boost::beast::http::status::method_not_allowed, "method not allowed");
            }
            return;
        }

        const std::string rest = target.substr(10);
        const size_t slash = rest.find('/');
        int id = 0;
        std::string action;
        if (slash == std::string::npos) {
            id = parse_id(rest);
        } else {
            id = parse_id(rest.substr(0, slash));
            action = rest.substr(slash + 1);
        }

        if (action.empty()) {
            if (method == boost::beast::http::verb::get) {
                const RepairRequest* r = service_.get_request(id);
                if (r == nullptr) {
                    set_error(res, boost::beast::http::status::not_found, "request not found");
                } else {
                    res.result(boost::beast::http::status::ok);
                    res.body() = boost::json::serialize(serialize_request(*r));
                }
            }
            else if (method == boost::beast::http::verb::put) {
                const std::string desc = parse_description_field(body_str);
                service_.change_description(id, desc);
                persist();
                set_status_ok(res, "updated");
            }
            else {
                set_error(res, boost::beast::http::status::method_not_allowed, "method not allowed");
            }
            return;
        }

        if (action == "assign") {
            if (method != boost::beast::http::verb::post) {
                set_error(res, boost::beast::http::status::method_not_allowed, "method not allowed");
                return;
            }
            const auto body = boost::json::parse(body_str);
            const int master_id = static_cast<int>(body.as_object().at("master_id").as_int64());
            service_.assign_master(id, master_id);
            persist();
            set_status_ok(res, "assigned");
        }
        else if (action == "start") {
            if (method != boost::beast::http::verb::post) {
                set_error(res, boost::beast::http::status::method_not_allowed, "method not allowed");
                return;
            }
            service_.start_work(id);
            persist();
            set_status_ok(res, "in_progress");
        }
        else if (action == "finish") {
            if (method != boost::beast::http::verb::post) {
                set_error(res, boost::beast::http::status::method_not_allowed, "method not allowed");
                return;
            }
            service_.finish_work(id);
            persist();
            set_status_ok(res, "success");
        }
        else if (action == "cancel") {
            if (method != boost::beast::http::verb::post) {
                set_error(res, boost::beast::http::status::method_not_allowed, "method not allowed");
                return;
            }
            service_.cancel_request(id);
            persist();
            set_status_ok(res, "cancelled");
        }
        else {
            set_error(res, boost::beast::http::status::not_found, "unknown action");
        }
    }

    void persist() {
        storage_.save(service_);
    }

    static std::string parse_name_field(const std::string& body_str) {
        const auto body = boost::json::parse(body_str);
        return std::string(body.as_object().at("name").as_string());
    }

    static std::string parse_description_field(const std::string& body_str) {
        const auto body = boost::json::parse(body_str);
        return std::string(body.as_object().at("description").as_string());
    }

    static int parse_id(const std::string& s) {
        size_t pos = 0;
        int id = std::stoi(s, &pos);
        if (pos != s.size())
            throw std::invalid_argument("invalid id format");
        return id;
    }

    static void set_created_id(boost::beast::http::response<boost::beast::http::string_body>& res, int id) {
        boost::json::object o;
        o["id"] = id;
        res.result(boost::beast::http::status::created);
        res.body() = boost::json::serialize(o);
    }

    static void set_status_ok(boost::beast::http::response<boost::beast::http::string_body>& res, const char* status) {
        boost::json::object o;
        o["status"] = status;
        res.result(boost::beast::http::status::ok);
        res.body() = boost::json::serialize(o);
    }

    static void set_error(boost::beast::http::response<boost::beast::http::string_body>& res,boost::beast::http::status code,const std::string& message) {
        res.result(code);
        boost::json::object o;
        o["error"] = message;
        res.body() = boost::json::serialize(o);
    }

    static boost::json::object serialize_client(const Client& c) {
        boost::json::object o;
        o["id"] = c.id;
        o["name"] = c.name;
        return o;
    }

    static boost::json::object serialize_master(const Master& m) {
        boost::json::object o;
        o["id"] = m.id;
        o["name"] = m.name;
        return o;
    }

    static boost::json::object serialize_request(const RepairRequest& r) {
        boost::json::object o;
        o["id"] = r.id;
        o["client_id"] = r.client_id;
        o["description"] = r.description;
        if (r.master_id >= 0)
            o["master_id"] = r.master_id;
        else
            o["master_id"] = nullptr;
        o["status"] = status_to_string(r.get_status());
        return o;
    }

    RepairService& service_;
    IStorage& storage_;
    std::mutex mtx_;
};