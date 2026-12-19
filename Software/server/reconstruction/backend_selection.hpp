#ifndef ARC_RECONSTRUCTION_BACKEND_SELECTION_HPP
#define ARC_RECONSTRUCTION_BACKEND_SELECTION_HPP

namespace arc
{
enum class Stage : unsigned char
{
    alignment,
    dense,
    meshing
};

struct Backend
{
    virtual ~Backend() = default;
    [[nodiscard]] virtual bool supports(Stage stage) const = 0;
};

// Caller owns both adapters. A missing stage must be reported before starting work.
[[nodiscard]] inline Backend* selectBackend(Stage stage, Backend* gpu, Backend* cpu)
{
    if (gpu && gpu->supports(stage))
        return gpu;
    if (cpu && cpu->supports(stage))
        return cpu;
    return nullptr;
}
} // namespace arc

#endif
