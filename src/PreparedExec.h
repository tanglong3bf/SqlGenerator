/**
 * @file PreparedExec.h
 * @brief Helper to execute a PreparedSql returned by SqlGenerator::getSql
 * through a drogon DbClient, binding values at runtime.
 *
 * drogon's execSqlSync takes a compile-time variadic argument list, which
 * cannot consume a runtime-sized PreparedSql::values directly. This header
 * streams the values into the public SqlBinder as RawParameter objects
 * instead, so any statement with any number and mix of bound values can be
 * executed with one call.
 *
 * @author tanglong3bf
 * @date 2026-12-27
 * @since 0.8.1
 */
#pragma once

#include "Param.h"
#include <drogon/orm/DbClient.h>
#include <exception>
#include <future>
#include <iomanip>
#include <sstream>

namespace tl::sql
{

/**
 * @brief Converts one bindable value to a PostgreSQL wire parameter.
 *
 * Text format is used for strings and doubles (the server parses them
 * according to the column type); bool and the fixed-width integers use
 * binary format in network byte order, matching the annotated column width.
 *
 * @param v The value produced by a #{} expression.
 * @return drogon::orm::RawParameter Ready to stream into a SqlBinder.
 *
 * @date 2026-12-27
 * @since 0.8.1
 */
inline drogon::orm::RawParameter toRaw(const SqlValue &v)
{
    using namespace drogon::orm;
    return std::visit(
        [](const auto &scalar) -> RawParameter {
            using T = std::decay_t<decltype(scalar)>;
            if constexpr (std::is_same_v<T, std::nullptr_t>)
            {
                return {nullptr, nullptr, 0, 0};  // NULL
            }
            else if constexpr (std::is_same_v<T, std::string>)
            {
                auto sp = std::make_shared<std::string>(scalar);
                return {sp, sp->data(), (int)sp->size(), 0};
            }
            else if constexpr (std::is_same_v<T, double>)
            {
                std::ostringstream os;
                os << std::setprecision(17) << scalar;
                auto sp = std::make_shared<std::string>(os.str());
                return {sp, sp->data(), (int)sp->size(), 0};
            }
            else if constexpr (std::is_same_v<T, bool>)
            {
                auto sp = std::make_shared<bool>(scalar);
                return {sp, (const char *)sp.get(), 1, 1};
            }
            else  // int16_t / int32_t / int64_t: binary, network byte order
            {
                auto sp = std::make_shared<T>(scalar);
                char *p = (char *)sp.get();
                if constexpr (sizeof(T) == 2)
                    *(uint16_t *)p = htons(*(uint16_t *)p);
                else if constexpr (sizeof(T) == 4)
                    *(uint32_t *)p = htonl(*(uint32_t *)p);
                else
                    *(uint64_t *)p = htonll(*(uint64_t *)p);
                return {sp, p, (int)sizeof(T), 1};
            }
        },
        v);
}

/**
 * @brief Executes a PreparedSql synchronously on a PostgreSQL DbClient.
 *
 * All values are streamed into the binder before execution, so the number
 * and types of placeholders do not affect compile cost. The shared_ptrs
 * inside the RawParameters keep the data alive until the statement runs.
 *
 * @param db The database client to execute on.
 * @param p The statement and bound values from SqlGenerator::getSql.
 * @return drogon::orm::Result The query result.
 * @throws drogon::orm::Failure On database errors, like execSqlSync.
 *
 * @date 2026-12-27
 * @since 0.8.1
 */
inline drogon::orm::Result execPrepared(const drogon::orm::DbClientPtr &db,
                                        const PreparedSql &p)
{
    auto binder = *db << p.sql;
    for (const auto &v : p.values)
        binder << toRaw(v);
    binder << drogon::orm::Mode::Blocking;
    drogon::orm::Result r(nullptr);
    binder >> [&r](const drogon::orm::Result &res) { r = res; };
    binder.exec();
    return r;
}

/**
 * @brief Executes a PreparedSql asynchronously on a PostgreSQL DbClient.
 *
 * The result callback fires on the client's event loop when the statement
 * completes. Without errorCb, database errors are rethrown inside the event
 * loop, like drogon's execSqlAsync.
 *
 * @param db The database client to execute on.
 * @param p The statement and bound values from SqlGenerator::getSql.
 * @param resultCb Called with the query result.
 * @param errorCb Optional; called with the exception on failure.
 *
 * @date 2026-12-27
 * @since 0.8.1
 */
inline void execPreparedAsync(const drogon::orm::DbClientPtr &db,
                              const PreparedSql &p,
                              const drogon::orm::QueryCallback &resultCb,
                              const drogon::orm::ExceptPtrCallback &errorCb =
                                  nullptr)
{
    auto binder = *db << p.sql;
    for (const auto &v : p.values)
        binder << toRaw(v);
    binder >> resultCb;
    if (errorCb)
        binder >> errorCb;
    binder.exec();
}

/**
 * @brief Executes a PreparedSql and returns a future for the result.
 *
 * Bridges execPreparedAsync: the future yields the Result or rethrows the
 * database error on get().
 *
 * @param db The database client to execute on.
 * @param p The statement and bound values from SqlGenerator::getSql.
 * @return std::future<drogon::orm::Result> Resolved with the query result.
 *
 * @date 2026-12-27
 * @since 0.8.1
 */
inline std::future<drogon::orm::Result> execPreparedFuture(
    const drogon::orm::DbClientPtr &db, const PreparedSql &p)
{
    auto promise =
        std::make_shared<std::promise<drogon::orm::Result>>();
    auto future = promise->get_future();
    execPreparedAsync(
        db,
        p,
        [promise](const drogon::orm::Result &res) {
            promise->set_value(res);
        },
        [promise](const std::exception_ptr &e) {
            promise->set_exception(e);
        });
    return future;
}

#ifdef __cpp_impl_coroutine
/**
 * @brief Executes a PreparedSql as a co_awaitable awaiter.
 *
 * Same pattern as drogon's execSqlCoro: the awaiter owns the binder, wires
 * both callbacks and starts execution on await_suspend.
 *
 * @param db The database client to execute on.
 * @param p The statement and bound values from SqlGenerator::getSql.
 * @return drogon::orm::internal::SqlAwaiter Await for the query result.
 *
 * @date 2026-12-27
 * @since 0.8.1
 */
inline drogon::orm::internal::SqlAwaiter execPreparedCoro(
    const drogon::orm::DbClientPtr &db, const PreparedSql &p)
{
    auto binder = *db << p.sql;
    for (const auto &v : p.values)
        binder << toRaw(v);
    return drogon::orm::internal::SqlAwaiter(std::move(binder));
}
#endif

}  // namespace tl::sql
