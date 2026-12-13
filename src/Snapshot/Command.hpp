// Maya
#include <maya/MPxCommand.h>
#include <maya/MStatus.h>
#include <maya/MSyntax.h>

// Internal
#include "Internal.hpp"
#include "Renderer.hpp"

INTERNAL_NAMESPACE_OPEN

namespace Snapshot {

class UVSnapshotCommand : public MPxCommand
{
public:
    static MSyntax new_syntax();
    static void* creator() { return new UVSnapshotCommand; }
    static const char* command_name() { return "uv_snapshot"; }
    MStatus doIt(const MArgList& args) override;
};

} // namespace Snapshot

INTERNAL_NAMESPACE_CLOSE
