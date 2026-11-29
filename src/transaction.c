#include "banking.h"
#include <limits.h>

static int execute_sql(const char *sql)
{
    return sqlite3_exec(db, sql, NULL, NULL, NULL);
}

static int get_balance(int id, long long *balance)
{
    sqlite3_stmt *stmt = NULL;

    const char *sql =
        "SELECT balance FROM accounts WHERE id = ?";

    if (sqlite3_prepare_v2(db, sql, -1, &stmt, NULL) != SQLITE_OK)
        return -1;

    sqlite3_bind_int(stmt, 1, id);

    int rc = sqlite3_step(stmt);

    if (rc == SQLITE_ROW)
    {
        *balance = sqlite3_column_int64(stmt, 0);
        sqlite3_finalize(stmt);
        return 0;
    }

    sqlite3_finalize(stmt);
    return -1;
}

static int update_balance(int id, long long amount)
{
    sqlite3_stmt *stmt = NULL;

    const char *sql =
        "UPDATE accounts SET balance = ? WHERE id = ?";

    if (sqlite3_prepare_v2(db, sql, -1, &stmt, NULL) != SQLITE_OK)
        return -1;

    sqlite3_bind_int64(stmt, 1, amount);
    sqlite3_bind_int(stmt, 2, id);

    int rc = sqlite3_step(stmt);
    int changed = sqlite3_changes(db);

    sqlite3_finalize(stmt);

    return (rc == SQLITE_DONE && changed == 1) ? 0 : -1;
}

static int record_transaction(
    const char *type,
    int from,
    int to,
    long long amount)
{
    sqlite3_stmt *stmt = NULL;

    const char *sql =
        "INSERT INTO transactions "
        "(type, from_account, to_account, amount, status) "
        "VALUES (?, ?, ?, ?, 'SUCCESS')";

    if (sqlite3_prepare_v2(db, sql, -1, &stmt, NULL) != SQLITE_OK)
        return -1;

    sqlite3_bind_text(stmt, 1, type, -1, SQLITE_TRANSIENT);

    if (from > 0)
        sqlite3_bind_int(stmt, 2, from);
    else
        sqlite3_bind_null(stmt, 2);

    if (to > 0)
        sqlite3_bind_int(stmt, 3, to);
    else
        sqlite3_bind_null(stmt, 3);

    sqlite3_bind_int64(stmt, 4, amount);

    int rc = sqlite3_step(stmt);

    sqlite3_finalize(stmt);

    return rc == SQLITE_DONE ? 0 : -1;
}

static int create_account(
    const char *name,
    char *response,
    size_t response_size)
{
    sqlite3_stmt *stmt = NULL;

    if (execute_sql("BEGIN IMMEDIATE") != SQLITE_OK)
        return -1;

    const char *sql =
        "INSERT INTO accounts(name, balance) VALUES(?, 0)";

    if (sqlite3_prepare_v2(db, sql, -1, &stmt, NULL) != SQLITE_OK)
        goto rollback;

    sqlite3_bind_text(stmt, 1, name, -1, SQLITE_TRANSIENT);

    if (sqlite3_step(stmt) != SQLITE_DONE)
    {
        sqlite3_finalize(stmt);
        goto rollback;
    }

    sqlite3_finalize(stmt);

    long long id = sqlite3_last_insert_rowid(db);

    char details[256];

    snprintf(details, sizeof(details),
             "Created account %lld", id);

    if (audit_event("ACCOUNT_CREATED", details) != 0)
        goto rollback;

    if (execute_sql("COMMIT") != SQLITE_OK)
        goto rollback;

    snprintf(response, response_size,
             "SUCCESS Account created ID=%lld", id);

    return 0;

rollback:

    execute_sql("ROLLBACK");

    snprintf(response, response_size,
             "ERROR Account creation failed");

    return -1;
}

static int money_operation(
    const char *type,
    int from,
    int to,
    long long amount,
    char *response,
    size_t response_size)
{
    long long balance;

    if (amount <= 0)
    {
        snprintf(response, response_size, "ERROR Invalid amount");
        return -1;
    }

    if (execute_sql("BEGIN IMMEDIATE") != SQLITE_OK)
    {
        snprintf(response, response_size,
                 "ERROR Transaction unavailable");
        return -1;
    }

    if (strcmp(type, "DEPOSIT") == 0)
    {
        if (get_balance(to, &balance) != 0 ||
            balance > LLONG_MAX - amount)
            goto rollback;

        if (update_balance(to, balance + amount) != 0)
            goto rollback;
    }
    else if (strcmp(type, "WITHDRAW") == 0)
    {
        if (get_balance(from, &balance) != 0 ||
            balance < amount)
            goto rollback;

        if (update_balance(from, balance - amount) != 0)
            goto rollback;
    }
    else if (strcmp(type, "TRANSFER") == 0)
    {
        long long receiver_balance;

        if (from == to ||
            get_balance(from, &balance) != 0 ||
            get_balance(to, &receiver_balance) != 0 ||
            balance < amount ||
            receiver_balance > LLONG_MAX - amount)
            goto rollback;

        if (update_balance(from, balance - amount) != 0)
            goto rollback;

        if (update_balance(to, receiver_balance + amount) != 0)
            goto rollback;
    }
    else
    {
        goto rollback;
    }

    if (record_transaction(type, from, to, amount) != 0)
        goto rollback;

    char details[256];

    snprintf(details, sizeof(details),
             "%s from=%d to=%d amount_paise=%lld",
             type, from, to, amount);

    if (audit_event("TRANSACTION_SUCCESS", details) != 0)
        goto rollback;

    if (execute_sql("COMMIT") != SQLITE_OK)
        goto rollback;

    snprintf(response, response_size,
             "SUCCESS %s completed", type);

    return 0;

rollback:

    execute_sql("ROLLBACK");

    snprintf(response, response_size,
             "ERROR Transaction failed or insufficient funds");

    return -1;
}

int process_command(
    const char *request,
    char *response,
    size_t response_size)
{
    char command[32] = {0};
    char name[64] = {0};

    int a = 0, b = 0;
    long long amount = 0;

    pthread_mutex_lock(&db_mutex);

    int result = -1;

    if (sscanf(request, "%31s", command) != 1)
        goto done;

    if (strcmp(command, "CREATE") == 0)
    {
        if (sscanf(request, "%*s %63s", name) == 1)
        {
            result = create_account(name, response, response_size);
        }
        else
        {
            snprintf(response, response_size,
                     "ERROR Usage: CREATE name");
        }
    }
    else if (strcmp(command, "DEPOSIT") == 0)
    {
        if (sscanf(request, "%*s %d %lld", &a, &amount) == 2)
        {
            result = money_operation(
                "DEPOSIT", 0, a, amount,
                response, response_size);
        }
        else
        {
            snprintf(response, response_size,
                     "ERROR Usage: DEPOSIT account amount_paise");
        }
    }
    else if (strcmp(command, "WITHDRAW") == 0)
    {
        if (sscanf(request, "%*s %d %lld", &a, &amount) == 2)
        {
            result = money_operation(
                "WITHDRAW", a, 0, amount,
                response, response_size);
        }
        else
        {
            snprintf(response, response_size,
                     "ERROR Usage: WITHDRAW account amount_paise");
        }
    }
    else if (strcmp(command, "TRANSFER") == 0)
    {
        if (sscanf(request, "%*s %d %d %lld",
                   &a, &b, &amount) == 3)
        {
            result = money_operation(
                "TRANSFER", a, b, amount,
                response, response_size);
        }
        else
        {
            snprintf(response, response_size,
                     "ERROR Usage: TRANSFER from to amount_paise");
        }
    }
    else if (strcmp(command, "BALANCE") == 0)
    {
        if (sscanf(request, "%*s %d", &a) == 1)
        {
            long long balance;

            if (get_balance(a, &balance) == 0)
            {
                snprintf(response, response_size,
                         "SUCCESS Balance=%lld paise", balance);

                result = 0;
            }
            else
            {
                snprintf(response, response_size,
                         "ERROR Account not found");
            }
        }
        else
        {
            snprintf(response, response_size,
                     "ERROR Usage: BALANCE account");
        }
    }
    else
    {
        snprintf(response, response_size,
                 "ERROR Unknown command");
    }

done:

    pthread_mutex_unlock(&db_mutex);

    return result;
}