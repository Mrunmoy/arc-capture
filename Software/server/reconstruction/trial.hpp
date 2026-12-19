#ifndef ARC_RECONSTRUCTION_TRIAL_HPP
#define ARC_RECONSTRUCTION_TRIAL_HPP

#include <QString>
#include <atomic>
#include <functional>

namespace arc
{
// Run on a worker thread. The cancellation flag must outlive the job.
struct Trial
{
    QString binary;
    QString folder;
    bool dense = false;
    std::atomic_bool& cancelled;
    std::function<void(QString)> report;
    QString gpuMatcher;
    QString tabletopInput;
    [[nodiscard]] QString run() const;
};
} // namespace arc

#endif
