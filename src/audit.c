#include "banking.h"

int audit_event(const char *event, const char *details)
{
    sqlite3_stmt *stmt = NULL;

    const char *sql =
        "INSERT INTO audit_logs(event, details) VALUES(?, ?)";

    if (sqlite3_prepare_v2(db, sql, -1, &stmt, NULL) != SQLITE_OK)
    {
        return -1;
    }

    sqlite3_bind_text(stmt, 1, event, -1, SQLITE_TRANSIENT);

    sqlite3_bind_text(stmt, 2, details, -1, SQLITE_TRANSIENT);

    int rc = sqlite3_step(stmt);

    sqlite3_finalize(stmt);

    return rc == SQLITE_DONE ? 0 : -1;
}