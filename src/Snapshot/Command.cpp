// STD
#include <vector>
#include <filesystem>

// Maya
#include <maya/MArgDatabase.h>
#include <maya/MArgList.h>
#include <maya/MDagPath.h>
#include <maya/MItDag.h>
#include <maya/MGlobal.h>
#include <maya/MSelectionList.h>
#include <maya/MFnMesh.h>
#include <maya/MFloatArray.h>

// Internal
#include "Command.hpp"
#include "Renderer.hpp"

INTERNAL_NAMESPACE_OPEN

namespace {

MSelectionList get_selected_meshes()
{
    MSelectionList sel;
    MGlobal::getActiveSelectionList(sel);
    MSelectionList ret;

    MStatus status;

    for (int i = 0; i < sel.length(); ++i)
    {
        MDagPath dag;
        status = sel.getDagPath(i, dag);
        if (status)
        {
            MItDag iter(MItDag::kDepthFirst, MFn::kMesh);
            iter.reset(dag);

            for (; !iter.isDone(); iter.next())
            {
                MDagPath mesh;
                iter.getPath(mesh);

                MFnDagNode fn_dag(mesh, &status);
                if (!status) continue;

                if (fn_dag.isIntermediateObject()) continue;

                ret.add(mesh);
            }
        }
    }

    return ret;
}

MStatus draw_uvs(const MFnMesh& mesh, const MFloatArray& u_array, const MFloatArray& v_array, Snapshot::Renderer& renderer)
{
    // Extract polygon-to-UV
    MIntArray uv_count;
    MIntArray uv_ids;

    MStatus status = mesh.getAssignedUVs(uv_count, uv_ids);

    if (!status)
        return status;

    unsigned int uv_index = 0;
    for (unsigned int face = 0; face < uv_count.length(); ++face)
    {
        unsigned int count = uv_count[face];
        if (count < 2)
        {
            uv_index += count;
            continue;
        }

        for (unsigned int j = 0; j < count; ++j)
        {
            unsigned int current = uv_index + j;
            unsigned int next = uv_index + ((j + 1) % count);

            int id_a = uv_ids[current];
            int id_b = uv_ids[next];

            if (id_a < 0 || id_b < 0 || id_a >= (int)u_array.length() || id_b >= (int)u_array.length())
                continue;

            const Snapshot::Point a { u_array[id_a], v_array[id_a] };
            const Snapshot::Point b { u_array[id_b], v_array[id_b] };
            renderer.draw_uv_edge(a, b);
        }

        uv_index += count;
    }

    return MS::kSuccess;
}

} // namespace

namespace Snapshot {

inline constexpr const char* k_output_flag = "-o";
inline constexpr const char* k_output_long_flag = "-output";

inline constexpr const char* k_resolution_flag = "-r";
inline constexpr const char* k_resolution_long_flag = "-resolution";

struct UVDetail
{
    MFnMesh* mesh = nullptr;
    MFloatArray u;
    MFloatArray v;
    float min_u = 0.f, min_v = 0.f, max_u = 0.f, max_v = 0.f;

    // inline operator bool() const { return (bool)mesh; }
    bool is_valid() const { return (bool)mesh; }
};

void parse_args(const MSyntax& syntax, const MArgList& args, MString& output_path, int& resolution, MStatus* ret)
{
    /// Parse args
    MArgDatabase arg_db(syntax, args, ret);

    if (!(*ret))
    {
        MGlobal::displayError("Unable to parse arguments.");
        return;
    }

    if (arg_db.isFlagSet(k_output_flag))
        *ret = arg_db.getFlagArgument(k_output_flag, 0, output_path);

    if (arg_db.isFlagSet(k_resolution_flag))
        *ret = arg_db.getFlagArgument(k_resolution_flag, 0, resolution);
}

MSyntax UVSnapshotCommand::new_syntax()
{
    MSyntax syntax;

    syntax.addFlag(k_output_flag, k_output_long_flag, MSyntax::kString);
    syntax.addFlag(k_resolution_flag, k_resolution_long_flag, MSyntax::kUnsigned);

    return syntax;
}

MStatus UVSnapshotCommand::doIt(const MArgList& args)
{
    /// Defaults if nothing is provided, we save to the current working directory
    MString output_path = "uv_snapshot.png";
    int resolution = 2048;

    MStatus status;
    parse_args(syntax(), args, output_path, resolution, &status);

    if (!status)
    {
        MGlobal::displayError("Unable to parse provided arguments.");
        return status;
    }

    if (resolution < 64 || resolution > 16384)
    {
        MGlobal::displayError("Invalid image resolution.");
        return MS::kFailure;
    }

    // Filetype
    std::filesystem::path path = output_path.asChar();
    const std::string extension = path.extension().string();
    if (extension.empty())
    {
        MGlobal::displayError("Provided output path does not have an extension.");
        return MS::kFailure;
    }

    const MString& format = extension.substr(1).c_str();

    // Get selected meshes
    const MSelectionList meshes = get_selected_meshes();
    const int count = meshes.length();

    if (count == 0)
    {
        MGlobal::displayError("Select a polygon mesh.");
        return MS::kFailure;
    }

    // Initialize renderer
    Renderer renderer;
    renderer.set_resolution(resolution, resolution);

    if (!renderer.initialize())
    {
        MGlobal::displayError("Could not initialize image.");
        return MS::kFailure;
    }

    std::vector<UVDetail> uv_details;
    uv_details.resize(count);

    // The least and max values for the uvs of the selected meshes
    float image_min_u = 0.f, image_min_v = 0.f, image_max_u = 0.f, image_max_v = 0.f;
    float image_largest_range = 0.f;

    for (int i = 0; i < count; ++i)
    {
        MDagPath dag_path;
        status = meshes.getDagPath(i, dag_path);

        if (!status) return status;

        // Is the transform and not the underlying mesh...
        if (dag_path.node().hasFn(MFn::kTransform))
        {
            status = dag_path.extendToShape();
            if (!status) continue;
        }

        UVDetail& detail = uv_details[i];
        detail.mesh = new MFnMesh(dag_path, &status);
        // MFnMesh mesh(dag_path, &status);
        if (!status)
        {
            detail.mesh = nullptr;
            continue;
        }

        status = detail.mesh->getUVs(detail.u, detail.v);
        if (!status)
        {
            // Could not retrived uvs from the selected mesh
            // in such case we don't need the mesh anymore
            delete detail.mesh;
            detail.mesh = nullptr;

            continue;
        }

        if (!calculate_bounds(detail.u, detail.v, detail.min_u, detail.min_v, detail.max_u, detail.max_v))
        {
            MString the_warning("Mesh has no valid UV coordinates: ");
            the_warning += detail.mesh->absoluteName();
            MGlobal::displayWarning(the_warning);
            continue;
        }

        // Add padding and preserve equal UV scale.
        const float padding = 0.15f;

        float range_u = std::max(detail.max_u - detail.min_u, 0.001f);
        float range_v = std::max(detail.max_v - detail.min_v, 0.001f);

        float largest_range = std::max(range_u, range_v);
        largest_range += padding * 2.0f;

        float centerU = (detail.min_u + detail.max_u) * 0.5f;
        float centerV = (detail.min_v + detail.max_v) * 0.5f;

        detail.min_u = centerU - largest_range * 0.5f;
        detail.max_u = centerU + largest_range * 0.5f;

        detail.min_v = centerV - largest_range * 0.5f;
        detail.max_v = centerV + largest_range * 0.5f;

        /// Update the min and max uvs for the image
        image_min_u = std::min(image_min_u, detail.min_u);
        image_min_v = std::min(image_min_v, detail.min_v);

        image_max_u = std::max(image_max_u, detail.max_u);
        image_max_v = std::max(image_max_v, detail.max_v);

        image_largest_range = std::max(largest_range, image_largest_range);
    }

    renderer.set_min_uv(image_min_u, image_min_v);

    const float margin = resolution * 0.04f;
    renderer.set_scale((resolution - margin * 2.0f) / image_largest_range);

    /// Check if we actually need to center the UV?
    // const float offset_x = (resolution - image_largest_range * renderer.scale()) * 0.25f;
    // renderer.set_offset(offset_x, offset_x);

    // Draw background grid.
    renderer.draw_sub_grid(image_max_u, image_max_v, 0.1);
    renderer.draw_grid(image_max_u, image_max_v);

    for (int i = 0; i < static_cast<int>(uv_details.size()); ++i)
    {
        UVDetail& detail = uv_details[i];
        if (detail.is_valid())
        {
            draw_uvs(*detail.mesh, detail.u, detail.v, renderer);

            delete detail.mesh;
            detail.mesh = nullptr;
        }
    }

    /// Save image output
    if (!renderer.save(output_path, format))
    {
        MGlobal::displayError("Failed to save UV snapshot.");
        return MS::kFailure;
    }

    MGlobal::displayInfo(MString("UV snapshot saved: ") + output_path);
    return MS::kSuccess;
}

} // namespace Snapshot

INTERNAL_NAMESPACE_CLOSE
