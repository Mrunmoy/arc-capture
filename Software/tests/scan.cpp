#include "../server/capture/scan.hpp"

using namespace arc;

int main()
{
    Scan scan;
    if (scan.start(12) || scan.focus())
        return 1;
    scan.connectCamera();
    if (scan.start(12) || !scan.focus() || scan.start(0) || !scan.start(12))
        return 2;
    const auto first = scan.pending();
    if (scan.save(first) || !scan.settled(first) || scan.settled(first) || !scan.save(first) ||
        scan.save(first))
        return 3;
    const auto second = scan.pending();
    scan.stop();
    if (scan.saved() != 1 || scan.settled(second) || scan.phase() != Phase::Stopped)
        return 4;
    Scan next;
    next.connectCamera();
    next.focus();
    next.start(2);
    auto id = next.pending();
    next.settled(id);
    next.stop();
    if (!next.save(id) || next.save(id) || next.saved() != 1 || next.phase() != Phase::Stopped)
        return 5;
    Scan complete;
    complete.connectCamera();
    complete.focus();
    complete.start(2);
    for (int i = 0; i < 2; ++i)
    {
        auto frame = complete.pending();
        if (!complete.settled(frame) || !complete.save(frame))
            return 6;
    }
    complete.stop();
    if (complete.phase() != Phase::Complete || complete.saved() != 2 || complete.start(3))
        return 7;
    return 0;
}
