#pragma once
#include <memory>
#include <string>
#include <stdexcept>

enum class RequestStatus {
    New = 0,
    Assigned = 1,
    InProgress = 2,
    Success = 3,
    Cancelled = 4
};

struct RepairRequest;

class IRequestState {
public:
    virtual ~IRequestState() = default;

    virtual RequestStatus status() const = 0;

    virtual void assign(RepairRequest&, int) const {
        throw std::runtime_error("operation not allowed in current status");
    }

    virtual void start(RepairRequest&) const {
        throw std::runtime_error("operation not allowed in current status");
    }

    virtual void finish(RepairRequest&) const {
        throw std::runtime_error("operation not allowed in current status");
    }

    virtual void cancel(RepairRequest&) const {
        throw std::runtime_error("operation not allowed in current status");
    }

    virtual void change_description(RepairRequest&,const std::string&) const {
        throw std::runtime_error("operation not allowed in current status");
    }
};

inline const char* status_to_string(RequestStatus s) {
    switch (s) {
        case RequestStatus::New: return "New";
        case RequestStatus::Assigned: return "Assigned";
        case RequestStatus::InProgress: return "InProgress";
        case RequestStatus::Success: return "Success";
        case RequestStatus::Cancelled: return "Cancelled";
        default: return "Unknown";
    }
}

struct Client {
    int id = 0;
    std::string name;
};

struct Master {
    int id = 0;
    std::string name;
};

struct RepairRequest {
    int id=0;
    int client_id=0;
    int master_id=-1;
    std::string description;
    std::shared_ptr<IRequestState> state;
    RequestStatus get_status() const {
        if (!state)
            throw std::runtime_error("Request state is not initialized");
        return state->status();
    }
};

class NotFoundError : public std::runtime_error {
public:
    explicit NotFoundError(const std::string& message) :
    std::runtime_error(message) {}
};