#include "banking.h"

sqlite3 *db = NULL;

pthread_mutex_t db_mutex = PTHREAD_MUTEX_INITIALIZER;

int init_database(void)
{
    int rc = sqlite3_open("bank.db", &db);

    if (rc != SQLITE_OK)
    {
        fprintf(stderr, "Database error: %s\n",
                sqlite3_errmsg(db));
        return -1;
    }

    sqlite3_busy_timeout(db, 5000);

    const char *sql =
        "PRAGMA journal_mode=WAL;"
        "PRAGMA foreign_keys=ON;"
        "PRAGMA synchronous=FULL;"

        "CREATE TABLE IF NOT EXISTS accounts ("
        "id INTEGER PRIMARY KEY AUTOINCREMENT,"
        "name TEXT NOT NULL,"
        "balance INTEGER NOT NULL DEFAULT 0 CHECK(balance >= 0)"
        ");"

        "CREATE TABLE IF NOT EXISTS transactions ("
        "id INTEGER PRIMARY KEY AUTOINCREMENT,"
        "type TEXT NOT NULL,"
        "from_account INTEGER,"
        "to_account INTEGER,"
        "amount INTEGER NOT NULL,"
        "status TEXT NOT NULL,"
        "timestamp DATETIME DEFAULT CURRENT_TIMESTAMP"
        ");"

        "CREATE TABLE IF NOT EXISTS audit_logs ("
        "id INTEGER PRIMARY KEY AUTOINCREMENT,"
        "event TEXT NOT NULL,"
        "details TEXT,"
        "timestamp DATETIME DEFAULT CURRENT_TIMESTAMP"
        ");";

    char *error = NULL;

    rc = sqlite3_exec(db, sql, NULL, NULL, &error);

    if (rc != SQLITE_OK)
    {
        fprintf(stderr, "Schema error: %s\n", error);
        sqlite3_free(error);
        return -1;
    }

    printf("[DATABASE] Initialized successfully\n");

    return 0;
}

void close_database(void)
{
    if (db != NULL)
    {
        sqlite3_close(db);
        db = NULL;
    }

    pthread_mutex_destroy(&db_mutex);
}