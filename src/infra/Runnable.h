#pragma once

#include <QThreadPool>

#include <functional>
#include <utility>

namespace miaolan {
namespace infra {

// 线程池任务的轻量包装：Qt 5.12 还没有 QRunnable::create，这里用函数对象补齐，
// 任务结束后由 QThreadPool 自动回收（autoDelete 默认开启）。
class FunctionRunnable : public QRunnable
{
public:
    explicit FunctionRunnable(std::function<void()> fn) : m_fn(std::move(fn)) {}

    void run() override
    {
        if (m_fn) {
            m_fn();
        }
    }

private:
    std::function<void()> m_fn;
};

// 把一段可调用对象投递到全局线程池执行。
inline void runInPool(std::function<void()> fn)
{
    QThreadPool::globalInstance()->start(new FunctionRunnable(std::move(fn)));
}

} // namespace infra
} // namespace miaolan
