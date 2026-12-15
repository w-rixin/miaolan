#pragma once

#include <QString>
#include <optional>
#include <utility>

namespace miaolan {

// 业务错误：message 给用户看（中文可读），technical 写日志（技术细节）。
struct Error {
    QString message;
    QString technical;
};

// 轻量 Result<T>：业务错误返回 Result，不拿异常做控制流。
template <typename T>
class Result
{
public:
    static Result success(T value)
    {
        Result result;
        result.m_value.emplace(std::move(value));
        return result;
    }

    static Result failure(Error error)
    {
        Result result;
        result.m_error = std::move(error);
        return result;
    }

    bool isOk() const { return m_value.has_value(); }
    explicit operator bool() const { return isOk(); }

    const T &value() const { return *m_value; }
    T &value() { return *m_value; }
    const Error &error() const { return m_error; }

private:
    std::optional<T> m_value;
    Error m_error;
};

} // namespace miaolan
