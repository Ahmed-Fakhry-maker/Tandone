#include "sqlite_repository.h"
#include <ctime>
#include <limits>

namespace dayapp {
namespace {
struct sqlite3;
struct sqlite3_stmt;
constexpr int OK = 0, ROW = 100, DONE = 101;
using Destructor = void (__stdcall *)(void*);
Destructor transientText() { return reinterpret_cast<Destructor>(static_cast<intptr_t>(-1)); }
struct Api {
    HMODULE module = nullptr;
    int (__stdcall *open16)(const void*, sqlite3**) = nullptr;
    int (__stdcall *close)(sqlite3*) = nullptr;
    int (__stdcall *prepare)(sqlite3*, const char*, int, sqlite3_stmt**, const char**) = nullptr;
    int (__stdcall *step)(sqlite3_stmt*) = nullptr;
    int (__stdcall *finalize)(sqlite3_stmt*) = nullptr;
    int (__stdcall *bindText16)(sqlite3_stmt*, int, const void*, int, Destructor) = nullptr;
    int (__stdcall *bindInt64)(sqlite3_stmt*, int, long long) = nullptr;
    long long (__stdcall *columnInt64)(sqlite3_stmt*, int) = nullptr;
    const void* (__stdcall *columnText16)(sqlite3_stmt*, int) = nullptr;
    long long (__stdcall *lastId)(sqlite3*) = nullptr;
    int (__stdcall *changes)(sqlite3*) = nullptr;
    int (__stdcall *busyTimeout)(sqlite3*, int) = nullptr;
    const char* (__stdcall *error)(sqlite3*) = nullptr;
    template<class T> void load(T& function, const char* name) {
        function = reinterpret_cast<T>(GetProcAddress(module, name));
        if (!function) throw std::runtime_error("Windows SQLite is missing a required function. Update Windows and try again.");
    }
    Api() {
        wchar_t system[MAX_PATH]{};
        if (!GetSystemDirectoryW(system, MAX_PATH)) throw std::runtime_error("Could not locate the Windows system directory.");
        std::wstring path = std::wstring(system) + L"\\winsqlite3.dll";
        module = LoadLibraryW(path.c_str());
        if (!module) throw std::runtime_error("Daylight requires the Windows SQLite component (Windows 10 version 1607 or newer).");
        try {
            load(open16, "sqlite3_open16"); load(close, "sqlite3_close");
            load(prepare, "sqlite3_prepare_v2"); load(step, "sqlite3_step"); load(finalize, "sqlite3_finalize");
            load(bindText16, "sqlite3_bind_text16"); load(bindInt64, "sqlite3_bind_int64");
            load(columnInt64, "sqlite3_column_int64"); load(columnText16, "sqlite3_column_text16");
            load(lastId, "sqlite3_last_insert_rowid"); load(changes, "sqlite3_changes");
            load(busyTimeout, "sqlite3_busy_timeout"); load(error, "sqlite3_errmsg");
        } catch (...) { FreeLibrary(module); module = nullptr; throw; }
    }
    ~Api() { if (module) FreeLibrary(module); }
};
struct Statement {
    Api& api;
    sqlite3* db;
    sqlite3_stmt* statement = nullptr;
    Statement(Api& api, sqlite3* db, const std::string& sql) : api(api), db(db) {
        if (api.prepare(db, sql.c_str(), -1, &statement, nullptr) != OK) {
            if (statement) api.finalize(statement);
            throw std::runtime_error(std::string("Database: ") + api.error(db));
        }
    }
    ~Statement() { api.finalize(statement); }
    void check(int code) {
        if (code != OK) throw std::runtime_error(std::string("Database: ") + api.error(db));
    }
    void integer(int index, long long value) { check(api.bindInt64(statement, index, value)); }
    void text(int index, const std::wstring& value) {
        check(api.bindText16(statement, index, value.c_str(), static_cast<int>(value.size() * sizeof(wchar_t)), transientText()));
    }
    int next() {
        int result = api.step(statement);
        if (result != ROW && result != DONE) throw std::runtime_error(std::string("Could not save or read tasks: ") + api.error(db));
        return result;
    }
    long long integer(int column) { return api.columnInt64(statement, column); }
    std::wstring text(int column) {
        auto value = static_cast<const wchar_t*>(api.columnText16(statement, column));
        return value ? value : L"";
    }
    Task task() {
        Task value;
        value.id = integer(0); value.title = text(1); value.completed = integer(2) != 0;
        value.starred = integer(3) != 0; value.createdAt = integer(4); value.updatedAt = integer(5);
        value.dueAt = integer(6); value.reminderMinutes = static_cast<int>(integer(7)); value.reminderDeliveredAt = integer(8);
        return value;
    }
};
std::string conditions(const Query& query) {
    std::string sql = " WHERE 1=1";
    if (query.filter == Filter::Important) sql += " AND starred=1 AND completed=0";
    if (query.filter == Filter::Completed) sql += " AND completed=1";
    if (!query.search.empty()) sql += " AND title LIKE ?1 ESCAPE '\\'";
    return sql;
}
void bindSearch(Statement& statement, const Query& query) {
    if (query.search.empty()) return;
    std::wstring pattern = L"%";
    for (wchar_t c : query.search) {
        if (c == L'%' || c == L'_' || c == L'\\') pattern += L'\\';
        pattern += c;
    }
    pattern += L'%';
    statement.text(1, pattern);
}
const char* fields = "id,title,completed,starred,created_at,updated_at,due_at,reminder_minutes,reminder_delivered_at";
const char* pendingReminders = " FROM tasks WHERE completed=0 AND due_at>0 AND reminder_minutes>=0 AND reminder_delivered_at=0";
}

struct SqliteRepository::Impl {
    Api api;
    sqlite3* db = nullptr;
    explicit Impl(const std::wstring& path) {
        if (api.open16(path.c_str(), &db) != OK) {
            std::string message = db ? api.error(db) : "not enough memory";
            if (db) api.close(db);
            db = nullptr;
            throw std::runtime_error("Could not open your tasks: " + message);
        }
        try {
            api.busyTimeout(db, 1000);
            execute("PRAGMA cache_size=-512");
            execute("PRAGMA temp_store=FILE");
            execute("PRAGMA journal_mode=DELETE");
            execute("PRAGMA synchronous=FULL");
            long long schema = 0;
            { Statement version(api, db, "PRAGMA user_version"); version.next(); schema = version.integer(0); }
            if (schema > 2) throw std::runtime_error("This task database belongs to a newer Daylight version. Update Daylight to open it.");
            if (schema == 0) {
                execute("BEGIN IMMEDIATE");
                try {
                    execute("CREATE TABLE IF NOT EXISTS tasks (id INTEGER PRIMARY KEY AUTOINCREMENT,title TEXT NOT NULL CHECK(length(title) BETWEEN 1 AND 240),completed INTEGER NOT NULL DEFAULT 0 CHECK(completed IN (0,1)),starred INTEGER NOT NULL DEFAULT 0 CHECK(starred IN (0,1)),created_at INTEGER NOT NULL,updated_at INTEGER NOT NULL)");
                    execute("CREATE INDEX IF NOT EXISTS tasks_order ON tasks(completed,starred DESC,id DESC)");
                    execute("PRAGMA user_version=1");
                    execute("COMMIT");
                } catch (...) { execute("ROLLBACK"); throw; }
            }
            if (schema < 2) {
                execute("BEGIN IMMEDIATE");
                try {
                    execute("ALTER TABLE tasks ADD COLUMN due_at INTEGER NOT NULL DEFAULT 0 CHECK(due_at BETWEEN 0 AND 32503679999)");
                    execute("ALTER TABLE tasks ADD COLUMN reminder_minutes INTEGER NOT NULL DEFAULT -1 CHECK(reminder_minutes IN (-1,0,5,15,30,60,1440))");
                    execute("ALTER TABLE tasks ADD COLUMN reminder_delivered_at INTEGER NOT NULL DEFAULT 0");
                    execute("CREATE INDEX tasks_reminders ON tasks(due_at-reminder_minutes*60,id) WHERE completed=0 AND due_at>0 AND reminder_minutes>=0 AND reminder_delivered_at=0");
                    execute("PRAGMA user_version=2");
                    execute("COMMIT");
                } catch (...) { execute("ROLLBACK"); throw; }
            }
        } catch (...) { api.close(db); db = nullptr; throw; }
    }
    ~Impl() { if (db) api.close(db); }
    void execute(const char* sql) {
        Statement statement(api, db, sql);
        while (statement.next() == ROW) {}
    }
};
SqliteRepository::SqliteRepository(const std::wstring& path) : impl_(new Impl(path)) {}
SqliteRepository::~SqliteRepository() = default;
Task SqliteRepository::insert(const std::wstring& title, std::int64_t dueAt, int reminderMinutes) {
    validateSchedule(dueAt, reminderMinutes);
    Statement statement(impl_->api, impl_->db, "INSERT INTO tasks(title,created_at,updated_at,due_at,reminder_minutes) VALUES(?1,?2,?2,?3,?4)");
    statement.text(1, validatedTitle(title)); statement.integer(2, static_cast<long long>(std::time(nullptr)));
    statement.integer(3, dueAt); statement.integer(4, reminderMinutes); statement.next();
    return get(impl_->api.lastId(impl_->db));
}
Task SqliteRepository::get(TaskId id) {
    Statement statement(impl_->api, impl_->db, std::string("SELECT ") + fields + " FROM tasks WHERE id=?1");
    statement.integer(1, id);
    if (statement.next() != ROW) throw std::runtime_error("This task no longer exists. Refresh the list and try again.");
    return statement.task();
}
void SqliteRepository::update(const Task& task) {
    validateSchedule(task.dueAt, task.reminderMinutes);
    Statement statement(impl_->api, impl_->db, "UPDATE tasks SET title=?1,completed=?2,starred=?3,updated_at=?4,reminder_delivered_at=CASE WHEN due_at=?6 AND reminder_minutes=?7 THEN reminder_delivered_at ELSE 0 END,due_at=?6,reminder_minutes=?7 WHERE id=?5");
    statement.text(1, validatedTitle(task.title)); statement.integer(2, task.completed); statement.integer(3, task.starred);
    statement.integer(4, static_cast<long long>(std::time(nullptr))); statement.integer(5, task.id);
    statement.integer(6, task.dueAt); statement.integer(7, task.reminderMinutes); statement.next();
    if (!impl_->api.changes(impl_->db)) throw std::runtime_error("This task no longer exists.");
}
void SqliteRepository::remove(TaskId id) {
    Statement statement(impl_->api, impl_->db, "DELETE FROM tasks WHERE id=?1");
    statement.integer(1, id); statement.next();
    if (!impl_->api.changes(impl_->db)) throw std::runtime_error("This task no longer exists.");
}
void SqliteRepository::restore(const Task& task) {
    validateSchedule(task.dueAt, task.reminderMinutes);
    Statement statement(impl_->api, impl_->db, "INSERT INTO tasks(id,title,completed,starred,created_at,updated_at,due_at,reminder_minutes,reminder_delivered_at) VALUES(?1,?2,?3,?4,?5,?6,?7,?8,?9)");
    statement.integer(1, task.id); statement.text(2, validatedTitle(task.title)); statement.integer(3, task.completed);
    statement.integer(4, task.starred); statement.integer(5, task.createdAt); statement.integer(6, task.updatedAt);
    statement.integer(7, task.dueAt); statement.integer(8, task.reminderMinutes); statement.integer(9, task.reminderDeliveredAt); statement.next();
}
int SqliteRepository::count(const Query& query) {
    Statement statement(impl_->api, impl_->db, "SELECT count(*) FROM tasks" + conditions(query));
    bindSearch(statement, query); statement.next();
    long long total = statement.integer(0);
    if (total > std::numeric_limits<int>::max()) throw std::runtime_error("This list is too large to display.");
    return static_cast<int>(total);
}
Counts SqliteRepository::counts() {
    Statement statement(impl_->api, impl_->db, "SELECT count(*),coalesce(sum(completed=0),0),coalesce(sum(starred=1 AND completed=0),0),coalesce(sum(completed=1),0) FROM tasks");
    statement.next();
    return {static_cast<int>(statement.integer(0)), static_cast<int>(statement.integer(1)), static_cast<int>(statement.integer(2)), static_cast<int>(statement.integer(3))};
}
std::vector<Task> SqliteRepository::page(const Query& query, int offset, int limit) {
    if (offset < 0 || limit < 1 || limit > 256) throw std::invalid_argument("Invalid task page size.");
    Statement statement(impl_->api, impl_->db, std::string("SELECT ") + fields + " FROM tasks" + conditions(query) + " ORDER BY completed ASC,starred DESC,id DESC LIMIT ?2 OFFSET ?3");
    bindSearch(statement, query); statement.integer(2, limit); statement.integer(3, offset);
    std::vector<Task> output;
    output.reserve(limit);
    while (statement.next() == ROW) output.push_back(statement.task());
    return output;
}
std::int64_t SqliteRepository::nextReminderAt() {
    Statement statement(impl_->api, impl_->db, std::string("SELECT coalesce(min(max(1,due_at-reminder_minutes*60)),0)") + pendingReminders);
    statement.next(); return statement.integer(0);
}
std::vector<Task> SqliteRepository::dueReminders(std::int64_t now, int limit) {
    if (limit < 1 || limit > 256) throw std::invalid_argument("Invalid reminder batch size.");
    Statement statement(impl_->api, impl_->db, std::string("SELECT ") + fields + pendingReminders + " AND due_at-reminder_minutes*60<=?1 ORDER BY due_at-reminder_minutes*60,id LIMIT ?2");
    statement.integer(1, now); statement.integer(2, limit);
    std::vector<Task> tasks;
    while (statement.next() == ROW) tasks.push_back(statement.task());
    return tasks;
}
void SqliteRepository::markReminderDelivered(const Task& task, std::int64_t now) {
    Statement statement(impl_->api, impl_->db, "UPDATE tasks SET reminder_delivered_at=?1 WHERE id=?2 AND due_at=?3 AND reminder_minutes=?4 AND reminder_delivered_at=0 AND completed=0");
    statement.integer(1, now); statement.integer(2, task.id); statement.integer(3, task.dueAt); statement.integer(4, task.reminderMinutes); statement.next();
}
}
