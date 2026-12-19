#ifndef ARC_TABLETOP_HPP
#define ARC_TABLETOP_HPP
#include <QString>
#include <atomic>
namespace arc
{
// Export a separate binary PLY for a single connected object above a dominant plane.
// Returns an empty string on success. Existing files are never replaced.
QString isolateTabletop(const QString& densePath, const QString& outputPath,
                        const std::atomic_bool& cancelled);
} // namespace arc
#endif
