// Maya
#include <maya/MFnPlugin.h>

// Internal
#include "Internal.hpp"
#include "Snapshot/Command.hpp"

using namespace INTERNAL_NAMESPACE;

MStatus initializePlugin(MObject object)
{
    MStatus status;

    MFnPlugin plugin(object, "Waaake", "1.0");

    // Register the command
    status = plugin.registerCommand(
        Snapshot::UVSnapshotCommand::command_name(),
        Snapshot::UVSnapshotCommand::creator,
        Snapshot::UVSnapshotCommand::new_syntax
    );
    CHECK_MSTATUS_AND_RETURN_IT(status);

    return status;
}

MStatus uninitializePlugin(MObject object)
{
    MStatus status;

    MFnPlugin plugin(object);

    // Deregister
    status = plugin.deregisterCommand(Snapshot::UVSnapshotCommand::command_name());
    CHECK_MSTATUS_AND_RETURN_IT(status);

    return status;
}
