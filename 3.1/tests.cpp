#include "domain.h"
#include "storage.h"
#include <cstdio>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>

struct TestFailure {
    std::string message;
};

void check(bool condition, const char* msg = "check failed") {
    if (!condition)
        throw TestFailure{msg};
}

template <typename ExceptionType, typename Func>
bool throws_exception(Func&& fn) {
    try {
        fn();
    } catch (const ExceptionType&) {
        return true;
    }
    return false;
}

int failed_tests = 0;

template <typename Func>
void run_test(const char* name, Func&& fn) {
    std::cout << "TEST: " << name << " ... ";
    try {
        fn();
        std::cout << "OK\n";
    } catch (const TestFailure& f) {
        ++failed_tests;
        std::cout << "FAIL\n    " << f.message << "\n";
    } catch (const std::exception& e) {
        ++failed_tests;
        std::cout << "FAIL\n    unexpected exception: " << e.what() << "\n";
    }
}

void test_cannot_delete_client_with_request() {
    RepairService s;
    int cid = s.create_client("Иван");
    s.create_request(cid, "Не работает экран");

    check(throws_exception<std::runtime_error>([&] { s.delete_client(cid); }));
    check(s.get_client(cid) != nullptr);
}

void test_cannot_delete_master_with_request() {
    RepairService s;
    int cid = s.create_client("Пётр");
    int mid = s.create_master("Алексей");
    int rid = s.create_request(cid, "Сломан разъём");
    s.assign_master(rid, mid);

    check(throws_exception<std::runtime_error>([&] { s.delete_master(mid); }));
    check(s.get_master(mid) != nullptr);
}

void test_can_delete_unreferenced_client_and_master() {
    RepairService s;
    int cid = s.create_client("Временный");
    int mid = s.create_master("Временный");
    s.delete_client(cid);
    s.delete_master(mid);
    check(s.get_client(cid) == nullptr);
    check(s.get_master(mid) == nullptr);
}

void test_client_and_master_crud_and_not_found() {
    RepairService s;
    check(s.get_client(42) == nullptr);
    check(s.get_master(42) == nullptr);
    check(s.get_request(42) == nullptr);

    int cid = s.create_client("Старое имя клиента");
    s.update_client(cid, "Новое имя клиента");
    check(s.get_client(cid) != nullptr);
    check(s.get_client(cid)->name == "Новое имя клиента");
    check(s.list_clients().size() == 1);

    check(throws_exception<std::invalid_argument>([&] { s.update_client(cid, ""); }));
    check(throws_exception<NotFoundError>([&] { s.update_client(999, "Имя"); }));
    check(throws_exception<NotFoundError>([&] { s.delete_client(999); }));

    int mid = s.create_master("Старое имя мастера");
    s.update_master(mid, "Новое имя мастера");
    check(s.get_master(mid) != nullptr);
    check(s.get_master(mid)->name == "Новое имя мастера");
    check(s.list_masters().size() == 1);

    check(throws_exception<std::invalid_argument>([&] { s.update_master(mid, ""); }));
    check(throws_exception<NotFoundError>([&] { s.update_master(999, "Имя"); }));
    check(throws_exception<NotFoundError>([&] { s.delete_master(999); }));
}

void test_empty_name_and_description_rejected() {
    RepairService s;

    check(throws_exception<std::invalid_argument>([&] { s.create_client(""); }));
    check(throws_exception<std::invalid_argument>([&] { s.create_master(""); }));

    int cid = s.create_client("Ок");
    check(throws_exception<std::invalid_argument>([&] { s.create_request(cid, ""); }));

    int rid = s.create_request(cid, "Нормальное описание");
    check(throws_exception<std::invalid_argument>([&] { s.change_description(rid, ""); }));
    check(s.get_request(rid)->description == "Нормальное описание");
}

void test_operations_on_nonexistent_entities() {
    RepairService s;
    check(throws_exception<NotFoundError>([&] { s.create_request(999, "Что-то сломалось"); }));

    int cid = s.create_client("Клиент");
    int rid = s.create_request(cid, "Поломка");

    check(throws_exception<NotFoundError>([&] { s.assign_master(rid, 999); }));
    check(s.get_request(rid)->get_status() == RequestStatus::New);
    check(s.get_request(rid)->master_id == RepairService::kNoMasterId);

    check(throws_exception<NotFoundError>([&] { s.assign_master(999, 1); }));
    check(throws_exception<NotFoundError>([&] { s.start_work(999); }));
    check(throws_exception<NotFoundError>([&] { s.finish_work(999); }));
    check(throws_exception<NotFoundError>([&] { s.cancel_request(999); }));
    check(throws_exception<NotFoundError>([&] { s.change_description(999, "Новое"); }));
}

void test_valid_lifecycle_new_to_success() {
    RepairService s;
    int cid = s.create_client("Мария");
    int mid = s.create_master("Сергей");
    int rid = s.create_request(cid, "Не включается");

    check(s.list_requests().size() == 1);
    check(s.get_request(rid)->get_status() == RequestStatus::New);
    check(s.get_request(rid)->master_id == RepairService::kNoMasterId);

    s.assign_master(rid, mid);
    check(s.get_request(rid)->get_status() == RequestStatus::Assigned);
    check(s.get_request(rid)->master_id == mid);

    s.start_work(rid);
    check(s.get_request(rid)->get_status() == RequestStatus::InProgress);
    check(s.get_request(rid)->master_id == mid);

    s.finish_work(rid);
    check(s.get_request(rid)->get_status() == RequestStatus::Success);
    check(s.get_request(rid)->master_id == mid);
}

void test_change_description_only_in_new() {
    RepairService s;
    int cid = s.create_client("Аня");
    int mid = s.create_master("Игорь");
    int rid = s.create_request(cid, "Старое описание");

    s.change_description(rid, "Новое описание");
    check(s.get_request(rid)->description == "Новое описание");

    s.assign_master(rid, mid);
    check(throws_exception<std::runtime_error>([&] { s.change_description(rid, "Ещё одно"); }));
    check(s.get_request(rid)->description == "Новое описание");
}

void test_cancel_allowed_only_from_new_and_assigned() {
    RepairService s;
    int cid = s.create_client("Оля");
    int mid = s.create_master("Дима");

    int r1 = s.create_request(cid, "Тест1");
    s.cancel_request(r1);
    check(s.get_request(r1)->get_status() == RequestStatus::Cancelled);

    int r2 = s.create_request(cid, "Тест2");
    s.assign_master(r2, mid);
    s.cancel_request(r2);
    check(s.get_request(r2)->get_status() == RequestStatus::Cancelled);
    check(s.get_request(r2)->master_id == mid);

    int r3 = s.create_request(cid, "Тест3");
    s.assign_master(r3, mid);
    s.start_work(r3);
    check(throws_exception<std::runtime_error>([&] { s.cancel_request(r3); }));
    check(s.get_request(r3)->get_status() == RequestStatus::InProgress);
}

void test_invalid_transitions_do_not_change_state() {
    RepairService s;
    int cid = s.create_client("Лёша");
    int mid = s.create_master("Паша");
    int mid2 = s.create_master("Влад");
    int rid = s.create_request(cid, "Проверка");

    check(throws_exception<std::runtime_error>([&] { s.start_work(rid); }));
    check(s.get_request(rid)->get_status() == RequestStatus::New);

    check(throws_exception<std::runtime_error>([&] { s.finish_work(rid); }));
    check(s.get_request(rid)->get_status() == RequestStatus::New);

    s.assign_master(rid, mid);

    check(throws_exception<std::runtime_error>([&] { s.assign_master(rid, mid2); }));
    check(s.get_request(rid)->get_status() == RequestStatus::Assigned);
    check(s.get_request(rid)->master_id == mid);

    check(throws_exception<std::runtime_error>([&] { s.finish_work(rid); }));
    check(s.get_request(rid)->get_status() == RequestStatus::Assigned);
}

void test_final_states_are_immutable() {
    RepairService s;
    int cid = s.create_client("Тимур");
    int mid = s.create_master("Рома");

    auto check_all_operations_rejected = [&](int rid, RequestStatus expected) {
        check(throws_exception<std::runtime_error>([&] { s.assign_master(rid, mid); }));
        check(throws_exception<std::runtime_error>([&] { s.start_work(rid); }));
        check(throws_exception<std::runtime_error>([&] { s.finish_work(rid); }));
        check(throws_exception<std::runtime_error>([&] { s.cancel_request(rid); }));
        check(throws_exception<std::runtime_error>([&] { s.change_description(rid, "Новое"); }));
        check(s.get_request(rid)->get_status() == expected);
    };

    int rid = s.create_request(cid, "Финал");
    s.assign_master(rid, mid);
    s.start_work(rid);
    s.finish_work(rid);
    check(s.get_request(rid)->get_status() == RequestStatus::Success);
    check_all_operations_rejected(rid, RequestStatus::Success);

    int rid2 = s.create_request(cid, "Отмена");
    s.cancel_request(rid2);
    check(s.get_request(rid2)->get_status() == RequestStatus::Cancelled);
    check_all_operations_rejected(rid2, RequestStatus::Cancelled);
}

void test_storage_save_and_load_preserves_state() {
    const std::string filename = "test_repair_storage.json";
    std::remove(filename.c_str());

    {
        RepairService original;
        int c1 = original.create_client("Клиент Один");
        int c2 = original.create_client("Клиент Два");
        original.delete_client(c2);

        int m1 = original.create_master("Мастер Один");

        int r1 = original.create_request(c1, "Новая заявка");
        int r2 = original.create_request(c1, "Заявка в работе");
        original.assign_master(r2, m1);
        original.start_work(r2);

        JsonFileStorage storage(filename);
        check(storage.save(original), "failed to save storage");

        RepairService restored;
        check(storage.load(restored), "failed to load storage");

        check(restored.list_clients().size() == 1);
        check(restored.get_client(c1) != nullptr);
        check(restored.get_client(c1)->name == "Клиент Один");
        check(restored.get_client(c2) == nullptr);

        check(restored.list_masters().size() == 1);
        check(restored.get_master(m1) != nullptr);
        check(restored.get_master(m1)->name == "Мастер Один");

        check(restored.list_requests().size() == 2);
        check(restored.get_request(r1)->get_status() == RequestStatus::New);
        check(restored.get_request(r1)->master_id == RepairService::kNoMasterId);
        check(restored.get_request(r2)->get_status() == RequestStatus::InProgress);
        check(restored.get_request(r2)->master_id == m1);

        int c3 = restored.create_client("Клиент Три");
        check(c3 == 3, "next_client_id was not preserved");

        restored.finish_work(r2);
        check(restored.get_request(r2)->get_status() == RequestStatus::Success);
    }

    std::remove(filename.c_str());
}

void test_storage_missing_and_corrupted_file() {
    const std::string missing_file = "nonexistent_repair_storage.json";
    std::remove(missing_file.c_str());

    RepairService service;
    JsonFileStorage missing_storage(missing_file);
    check(!missing_storage.load(service));

    const std::string broken_file = "broken_repair_storage.json";
    {
        std::ofstream out(broken_file);
        out << "{ broken json";
    }

    JsonFileStorage broken_storage(broken_file);
    check(throws_exception<std::runtime_error>([&] { broken_storage.load(service); }));

    std::remove(broken_file.c_str());
}

int main() {
    run_test("test_cannot_delete_client_with_request", test_cannot_delete_client_with_request);
    run_test("test_cannot_delete_master_with_request", test_cannot_delete_master_with_request);
    run_test("test_can_delete_unreferenced_client_and_master", test_can_delete_unreferenced_client_and_master);
    run_test("test_client_and_master_crud_and_not_found", test_client_and_master_crud_and_not_found);

    run_test("test_empty_name_and_description_rejected", test_empty_name_and_description_rejected);
    run_test("test_operations_on_nonexistent_entities", test_operations_on_nonexistent_entities);

    run_test("test_valid_lifecycle_new_to_success", test_valid_lifecycle_new_to_success);
    run_test("test_change_description_only_in_new", test_change_description_only_in_new);

    run_test("test_cancel_allowed_only_from_new_and_assigned", test_cancel_allowed_only_from_new_and_assigned);

    run_test("test_invalid_transitions_do_not_change_state", test_invalid_transitions_do_not_change_state);
    run_test("test_final_states_are_immutable", test_final_states_are_immutable);

    run_test("test_storage_save_and_load_preserves_state", test_storage_save_and_load_preserves_state);
    run_test("test_storage_missing_and_corrupted_file", test_storage_missing_and_corrupted_file);

    if (failed_tests > 0) {
        std::cout << "\nFailed tests: " << failed_tests << "\n";
        return 1;
    }
    std::cout << "\nAll tests passed.\n";
    return 0;
}
