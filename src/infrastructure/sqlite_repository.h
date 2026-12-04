#pragma once
#include "../platform/windows_util.h"
#include "../application/task_repository.h"
#include <memory>

namespace dayapp {
// SQLite's stable C ABI is resolved from the Windows system component. No DLL
// is searched for in the working directory or downloaded at application startup.
class SqliteRepository final : public TaskRepository {
    struct Impl;
    std::unique_ptr<Impl> impl_;
public:
    explicit SqliteRepository(const std::wstring& databasePath);
    ~SqliteRepository();
    SqliteRepository(const SqliteRepository&) = delete;
    SqliteRepository& operator=(const SqliteRepository&) = delete;
    Task insert(const std::wstring& title, std::int64_t dueAt = 0, int reminderMinutes = -1) override;
    Task get(TaskId id) override;
    void update(const Task& task) override;
    void remove(TaskId id) override;
    void restore(const Task& task) override;
    int count(const Query& query) override;
    Counts counts() override;
    std::vector<Task> page(const Query& query, int offset, int limit) override;
    std::int64_t nextReminderAt() override;
    std::vector<Task> dueReminders(std::int64_t now, int limit) override;
    void markReminderDelivered(const Task& task, std::int64_t now) override;
};
}
