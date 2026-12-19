#include "../server/reconstruction/backend_selection.hpp"

namespace
{
using namespace arc;

struct FakeBackend final : Backend
{
    bool available;
    Stage supported;

    FakeBackend(bool ready, Stage stage) : available(ready), supported(stage) {}

    bool supports(Stage stage) const override
    {
        return available && stage == supported;
    }
};
} // namespace

int main()
{
    FakeBackend gpu{true, Stage::alignment};
    FakeBackend cpu{true, Stage::alignment};
    if (selectBackend(Stage::alignment, &gpu, &cpu) != &gpu)
        return 1;
    if (selectBackend(Stage::alignment, nullptr, &cpu) != &cpu)
        return 2;
    gpu.available = false;
    if (selectBackend(Stage::alignment, &gpu, &cpu) != &cpu)
        return 3;
    gpu.available = true;
    cpu.supported = Stage::dense;
    if (selectBackend(Stage::dense, &gpu, &cpu) != &cpu)
        return 4;
    cpu.available = false;
    if (selectBackend(Stage::dense, &gpu, &cpu) != nullptr)
        return 5;
    if (selectBackend(Stage::alignment, nullptr, nullptr) != nullptr)
        return 6;
    return 0;
}
