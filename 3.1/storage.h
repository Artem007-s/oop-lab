#pragma once

#include "domain.h"

#include <boost/json.hpp>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <iterator>
#include <string>
#include <utility>

class JsonFileStorage : public IStorage {
public:
    explicit JsonFileStorage(std::string filename): filename_(std::move(filename)) {}

    bool save(const RepairService& service) override {
        try {
            boost::json::object root;

            boost::json::array clients_array;
            for (const auto& [id, client] : service.clients()) {
                (void)id;
                boost::json::object object;
                object["id"] = client.id;
                object["name"] = client.name;
                clients_array.push_back(object);
            }
            root["clients"] = clients_array;

            boost::json::array masters_array;
            for (const auto& [id, master] : service.masters()) {
                (void)id;
                boost::json::object object;
                object["id"] = master.id;
                object["name"] = master.name;
                masters_array.push_back(object);
            }
            root["masters"] = masters_array;

            boost::json::array requests_array;
            for (const auto& [id, request] : service.requests()) {
                (void)id;
                boost::json::object object;
                object["id"] = request.id;
                object["client_id"] = request.client_id;
                object["description"] = request.description;

                if (request.master_id >= 0)
                    object["master_id"] = request.master_id;
                else
                    object["master_id"] = nullptr;

                object["status"] = static_cast<int>(request.get_status());
                requests_array.push_back(object);
            }
            root["requests"] = requests_array;

            root["next_client_id"] = service.next_client_id();
            root["next_master_id"] = service.next_master_id();
            root["next_request_id"] = service.next_request_id();

            const std::string tmp_filename = filename_ + ".tmp";
            {
                std::ofstream output(tmp_filename, std::ios::trunc);
                if (!output)
                    return false;
                output << boost::json::serialize(root);
                output.flush();
                if (!output)
                    return false;
            }

            std::error_code ec;
            std::filesystem::rename(tmp_filename, filename_, ec);
            return !ec;
        } catch (...) {
            return false;
        }
    }

    bool load(RepairService& service) override {
        std::ifstream input(filename_);
        if (!input)
            return false;

        const std::string content((std::istreambuf_iterator<char>(input)),std::istreambuf_iterator<char>());

        if (content.empty())
            return false;

        try {
            const boost::json::value parsed = boost::json::parse(content);
            const boost::json::object& root = parsed.as_object();

            RepairService loaded;

            if (root.contains("clients")) {
                for (const auto& value : root.at("clients").as_array()) {
                    const auto& object = value.as_object();
                    Client client;
                    client.id = static_cast<int>(object.at("id").as_int64());
                    client.name = std::string(object.at("name").as_string());
                    loaded.load_client(client);
                }
            }

            if (root.contains("masters")) {
                for (const auto& value : root.at("masters").as_array()) {
                    const auto& object = value.as_object();
                    Master master;
                    master.id = static_cast<int>(object.at("id").as_int64());
                    master.name = std::string(object.at("name").as_string());
                    loaded.load_master(master);
                }
            }

            if (root.contains("requests")) {
                for (const auto& value : root.at("requests").as_array()) {
                    const auto& object = value.as_object();
                    RepairRequest request;
                    request.id = static_cast<int>(object.at("id").as_int64());
                    request.client_id =
                        static_cast<int>(object.at("client_id").as_int64());
                    request.description =
                        std::string(object.at("description").as_string());

                    if (!object.at("master_id").is_null())
                        request.master_id = static_cast<int>(object.at("master_id").as_int64());
                    else
                        request.master_id = RepairService::kNoMasterId;

                    const auto status_value = object.at("status").as_int64();
                    if (status_value < static_cast<int>(RequestStatus::New) ||status_value > static_cast<int>(RequestStatus::Cancelled))
                        throw std::runtime_error("unknown request status");

                    const auto status = static_cast<RequestStatus>(status_value);
                    loaded.load_request(request, status);
                }
            }

            int next_client_id = 1;
            int next_master_id = 1;
            int next_request_id = 1;

            if (root.contains("next_client_id"))
                next_client_id =static_cast<int>(root.at("next_client_id").as_int64());
            if (root.contains("next_master_id"))
                next_master_id =static_cast<int>(root.at("next_master_id").as_int64());
            if (root.contains("next_request_id"))
                next_request_id = static_cast<int>(root.at("next_request_id").as_int64());

            loaded.set_next_ids(next_client_id,next_master_id,next_request_id);

            service.swap(loaded);
            return true;
        } catch (const std::exception& e) {
            throw std::runtime_error("file " + filename_ + " is corrupted: " + e.what());
        }
    }

private:
    std::string filename_;
};
