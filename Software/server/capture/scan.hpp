#ifndef ARC_CAPTURE_SCAN_HPP
#define ARC_CAPTURE_SCAN_HPP

namespace arc
{
enum class Phase : unsigned char
{
    Searching,
    Preview,
    Ready,
    Moving,
    Uploading,
    Stopping,
    Stopped,
    Complete
};

// Each instance owns one scan. The adapter routes events by session before checking frame IDs.
class Scan
{
  public:
    Phase phase() const
    {
        return state;
    }
    int saved() const
    {
        return count;
    }
    int pending() const
    {
        return count + 1;
    }
    int total() const
    {
        return target;
    }

    void connectCamera()
    {
        if (state == Phase::Searching)
            state = Phase::Preview;
    }
    bool focus()
    {
        if (state != Phase::Preview && state != Phase::Ready)
            return false;
        state = Phase::Ready;
        return true;
    }
    bool start(int frames)
    {
        if (state != Phase::Ready || frames <= 0)
            return false;
        target = frames;
        state = Phase::Moving;
        return true;
    }
    bool settled(int frame)
    {
        if (state != Phase::Moving || frame != pending())
            return false;
        state = Phase::Uploading;
        return true;
    }
    void stop()
    {
        if (state == Phase::Moving)
            state = Phase::Stopped;
        else if (state == Phase::Uploading)
            state = Phase::Stopping;
    }
    bool save(int frame)
    {
        if ((state != Phase::Uploading && state != Phase::Stopping) || frame != pending())
            return false;
        ++count;
        if (state == Phase::Stopping)
            state = Phase::Stopped;
        else
            state = count == target ? Phase::Complete : Phase::Moving;
        return true;
    }

  private:
    Phase state = Phase::Searching;
    int count = 0;
    int target = 0;
};
} // namespace arc
#endif
