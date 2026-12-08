#pragma once

#include "entities.h"

#include <map>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

class RepairService;

class IStorage {
public:
    virtual ~IStorage() = default;
    virtual bool save(const RepairService& service) = 0;
    virtual bool load(RepairService& service) = 0;
};

class SuccessState final : public IRequestState {
public:
    RequestStatus status() const override {
        return RequestStatus::Success;
    }
};

class CancelledState final : public IRequestState {
public:
    RequestStatus status() const override {
        return RequestStatus::Cancelled;
    }
};

class InProgressState final : public IRequestState {
public:
    RequestStatus status() const override {
        return RequestStatus::InProgress;
    }
    void finish(RepairRequest& request) const override {
        request.state = std::make_shared<SuccessState>();
    }
};

class AssignedState final : public IRequestState {
public:
    RequestStatus status() const override {
        return RequestStatus::Assigned;
    }

    void start(RepairRequest& request) const override {
        request.state = std::make_shared<InProgressState>();
    }

    void cancel(RepairRequest& request) const override {
        request.state = std::make_shared<CancelledState>();
    }
};

class NewState final : public IRequestState {
public:
    RequestStatus status() const override {
        return RequestStatus::New;
    }

    void assign(RepairRequest& request, int master_id) const override {
        if (request.master_id >= 0)
            throw std::runtime_error("master already assigned");
        request.master_id = master_id;
        request.state = std::make_shared<AssignedState>();
    }

    void cancel(RepairRequest& request) const override {
        request.state = std::make_shared<CancelledState>();
    }

    void change_description(RepairRequest& request, const std::string& description) const override {
        request.description = description;
    }
};


class RepairService {
private:
    std::map<int, Client> clients_;
    std::map<int, Master> masters_;
    std::map<int, RepairRequest> requests_;

    int next_client_id_ = 1;
    int next_master_id_ = 1;
    int next_request_id_ = 1;

    static std::shared_ptr<IRequestState> make_state(RequestStatus status) {
        switch (status) {
            case RequestStatus::New: return std::make_shared<NewState>();
            case RequestStatus::Assigned: return std::make_shared<AssignedState>();
            case RequestStatus::InProgress: return std::make_shared<InProgressState>();
            case RequestStatus::Success: return std::make_shared<SuccessState>();
            case RequestStatus::Cancelled: return std::make_shared<CancelledState>();
            default: throw std::invalid_argument("unknown request status");
        }
    }
public:
    static constexpr int kNoMasterId = -1;

    int create_client(const std::string& name) {
        if (name.empty())
            throw std::invalid_argument("name cannot be empty");
        Client client;
        client.id = next_client_id_++;
        client.name = name;
        clients_[client.id] = client;
        return client.id;
    }

    const Client* get_client(int id) const {
        auto it = clients_.find(id);
        if (it == clients_.end())
            return nullptr;
        return &it->second;
    }

    void update_client(int id, const std::string& name) {
        auto it = clients_.find(id);
        if (it == clients_.end())
            throw NotFoundError("client not found");
        if (name.empty())
            throw std::invalid_argument("name cannot be empty");
        it->second.name = name;
    }

    void delete_client(int id) {
        if (clients_.find(id) == clients_.end())
            throw NotFoundError("client not found");
        for (const auto& [request_id, request] : requests_) {
            if (request.client_id == id)
                throw std::runtime_error("cannot delete client referenced by request");
        }
        clients_.erase(id);
    }

    std::vector<Client> list_clients() const {
        std::vector<Client> result;
        result.reserve(clients_.size());
        for (const auto& [id, client] : clients_) {
            result.push_back(client);
        }
        return result;
    }

    int create_master(const std::string& name) {
        if (name.empty())
            throw std::invalid_argument("name cannot be empty");

        Master master;
        master.id = next_master_id_++;
        master.name = name;
        masters_[master.id] = master;
        return master.id;
    }

    const Master* get_master(int id) const {
        auto it = masters_.find(id);
        if (it == masters_.end())
            return nullptr;
        return &it->second;
    }

    void update_master(int id, const std::string& name) {
        auto it = masters_.find(id);
        if (it == masters_.end())
            throw NotFoundError("master not found");
        if (name.empty())
            throw std::invalid_argument("name cannot be empty");
        it->second.name = name;
    }

    void delete_master(int id) {
        if (masters_.find(id) == masters_.end())
            throw NotFoundError("master not found");
        for (const auto& [request_id, request] : requests_) {
            if (request.master_id == id)
                throw std::runtime_error("cannot delete master referenced by request");
        }
        masters_.erase(id);
    }

    std::vector<Master> list_masters() const {
        std::vector<Master> result;
        result.reserve(masters_.size());
        for (const auto& [id, master] : masters_) {
            result.push_back(master);
        }
        return result;
    }

    int create_request(int client_id, const std::string& description) {
        if (clients_.find(client_id) == clients_.end())
            throw NotFoundError("client not found");
        if (description.empty())
            throw std::invalid_argument("description cannot be empty");

        RepairRequest request;
        request.id = next_request_id_++;
        request.client_id = client_id;
        request.description = description;
        request.master_id = kNoMasterId;
        request.state = std::make_shared<NewState>();

        requests_[request.id] = request;
        return request.id;
    }

    std::vector<RepairRequest> list_requests() const {
        std::vector<RepairRequest> result;
        result.reserve(requests_.size());
        for (const auto& [id, request] : requests_) {
            result.push_back(request);
        }
        return result;
    }

    const RepairRequest* get_request(int id) const {
        auto it = requests_.find(id);
        if (it == requests_.end())
            return nullptr;
        return &it->second;
    }

    void change_description(int request_id, const std::string& description) {
        auto it = requests_.find(request_id);
        if (it == requests_.end())
            throw NotFoundError("request not found");
        if (description.empty())
            throw std::invalid_argument("description cannot be empty");
        it->second.state->change_description(it->second, description);
    }

    void assign_master(int request_id, int master_id) {
        auto it = requests_.find(request_id);
        if (it == requests_.end())
            throw NotFoundError("request not found");
        if (masters_.find(master_id) == masters_.end())
            throw NotFoundError("master not found");
        it->second.state->assign(it->second, master_id);
    }

    void start_work(int request_id) {
        auto it = requests_.find(request_id);
        if (it == requests_.end())
            throw NotFoundError("request not found");
        it->second.state->start(it->second);
    }

    void finish_work(int request_id) {
        auto it = requests_.find(request_id);
        if (it == requests_.end())
            throw NotFoundError("request not found");
        it->second.state->finish(it->second);
    }

    void cancel_request(int request_id) {
        auto it = requests_.find(request_id);
        if (it == requests_.end())
            throw NotFoundError("request not found");
        it->second.state->cancel(it->second);
    }

    const std::map<int, Client>& clients() const { return clients_; }
    const std::map<int, Master>& masters() const { return masters_; }
    const std::map<int, RepairRequest>& requests() const { return requests_; }

    int next_client_id() const {
        return next_client_id_;
    }
    int next_master_id() const {
        return next_master_id_;
    }
    int next_request_id() const {
        return next_request_id_;
    }

    void clear() {
        clients_.clear();
        masters_.clear();
        requests_.clear();
        next_client_id_ = 1;
        next_master_id_ = 1;
        next_request_id_ = 1;
    }

    void set_next_ids(int client_id, int master_id, int request_id) {
        next_client_id_ = client_id;
        next_master_id_ = master_id;
        next_request_id_ = request_id;
    }

    void load_client(const Client& client) {
        clients_[client.id] = client;
    }

    void load_master(const Master& master) {
        masters_[master.id] = master;
    }

    void load_request(const RepairRequest& request, RequestStatus status) {
        RepairRequest copy = request;
        copy.state = make_state(status);
        requests_[copy.id] = std::move(copy);
    }

    void swap(RepairService& other) noexcept {
        clients_.swap(other.clients_);
        masters_.swap(other.masters_);
        requests_.swap(other.requests_);
        std::swap(next_client_id_, other.next_client_id_);
        std::swap(next_master_id_, other.next_master_id_);
        std::swap(next_request_id_, other.next_request_id_);
    }
};