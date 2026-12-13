// STD
#include <vector>
#include <iostream>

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

MStatus draw_uv_edge(const MFnMesh& mesh, const MFloatArray& u_array, const MFloatArray& v_array, Snapshot::Renderer& renderer)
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

MSyntax UVSnapshotCommand::new_syntax()
{
    MSyntax syntax;

    syntax.addFlag(k_output_flag, k_output_long_flag, MSyntax::kString);
    syntax.addFlag(k_resolution_flag, k_resolution_long_flag, MSyntax::kUnsigned);

    return syntax;
}

MStatus UVSnapshotCommand::doIt(const MArgList& args)
{
    MString output_path = "uvSnapshot.png";
    int resolution = 2048;

    // // Parse basic command arguments
    // for (unsigned int i = 0; i < args.length(); ++i)
    // {
    //     MString arg = args.asString(i);
    //     if ((arg == "-o" || arg == "-output") && i + 1 < args.length())
    //     {
    //         output_path = args.asString(++i);
    //     }
    //     else if ((arg == "-r" || arg == "-resolution") && i + 1 < args.length())
    //     {
    //         resolution = args.asInt(++i);
    //     }
    // }

    /// Parse args
    MStatus status = MS::kSuccess;
    MArgDatabase arg_db(syntax(), args, &status);

    if (!status)
    {
        MGlobal::displayError("Unable to parse provided arguments.");
        return MS::kFailure;
    }

    if (arg_db.isFlagSet(k_output_flag))
        status = arg_db.getFlagArgument(k_output_flag, 0, output_path);

    if (arg_db.isFlagSet(k_resolution_flag))
        status = arg_db.getFlagArgument(k_resolution_flag, 0, resolution);

    if (resolution < 64 || resolution > 16384)
    {
        MGlobal::displayError("Invalid image resolution.");
        return MS::kFailure;
    }

    // Get selected meshes
    const MSelectionList meshes = get_selected_meshes();
    const int count = meshes.length();

    // MSelectionList selection;
    // MGlobal::getActiveSelectionList(selection);
    // const int count = selection.length();

    if (count == 0)
    {
        MGlobal::displayError("Select a polygon mesh.");
        return MS::kFailure;
    }

    // Initialize renderer.
    Renderer renderer;
    renderer.set_resolution(resolution, resolution);
    // renderer.width = resolution;
    // renderer.height = resolution;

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
            // if (!status) return status;
            if (!status) continue;
        }

        // if (!dag_path.node().hasFn(MFn::kMesh))
        // {
        //     MGlobal::displayWarning("Selected object is not a polygon mesh.");
        //     continue;
        //     // return MS::kFailure;
        // }

        UVDetail& detail = uv_details[i];
        detail.mesh = new MFnMesh(dag_path, &status);
        // MFnMesh mesh(dag_path, &status);
        if (!status)
        {
            detail.mesh = nullptr;
            continue;
        }

        // // Extract UV coordinates.
        // MFloatArray u_array;
        // MFloatArray v_array;

        status = detail.mesh->getUVs(detail.u, detail.v);
        if (!status)
        {
            // Could not retrived uvs from the selected mesh
            // in such case we don't need 
            delete detail.mesh;
            detail.mesh = nullptr;

            continue;
        }

        // float min_u, min_v, max_u, max_v;

        if (!calculate_bounds(detail.u, detail.v, detail.min_u, detail.min_v, detail.max_u, detail.max_v))
        {
            MGlobal::displayWarning("Mesh has no valid UV coordinates.");
            continue;
            // return MS::kFailure;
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


    // MDagPath dag_path;
    // MStatus status = selection.getDagPath(0, dag_path);

    // if (!status) return status;
    // if (dag_path.node().hasFn(MFn::kTransform))
    // {
    //     status = dag_path.extendToShape();
    //     if (!status) return status;
    // }

    // if (!dag_path.node().hasFn(MFn::kMesh))
    // {
    //     MGlobal::displayError("Selected object is not a polygon mesh.");
    //     return MS::kFailure;
    // }

    // MFnMesh mesh(dag_path, &status);

    // if (!status) return status;

    // // Extract UV coordinates.
    // MFloatArray u_array;
    // MFloatArray v_array;

    // status = mesh.getUVs(u_array, v_array);
    // if (!status) return status;

    // float min_u, min_v, max_u, max_v;

    // if (!calculate_bounds(u_array, v_array, min_u, min_v, max_u, max_v))
    // {
    //     MGlobal::displayError("Mesh has no valid UV coordinates.");
    //     return MS::kFailure;
    // }

    // // Add padding and preserve equal UV scale.
    // const float padding = 0.15f;

    // float range_u = std::max(max_u - min_u, 0.001f);
    // float range_v = std::max(max_v - min_v, 0.001f);

    // float largest_range = std::max(range_u, range_v);
    // largest_range += padding * 2.0f;

    // float centerU = (min_u + max_u) * 0.5f;
    // float centerV = (min_v + max_v) * 0.5f;

    // min_u = centerU - largest_range * 0.5f;
    // max_u = centerU + largest_range * 0.5f;

    // min_v = centerV - largest_range * 0.5f;
    // max_v = centerV + largest_range * 0.5f;

    // // Initialize renderer.
    // Renderer renderer;
    // renderer.set_resolution(resolution, resolution);
    // // renderer.width = resolution;
    // // renderer.height = resolution;

    // if (!renderer.initialize())
    // {
    //     MGlobal::displayError("Could not initialize image.");
    //     return MS::kFailure;
    // }

    renderer.set_min_uv(image_min_u, image_min_v);
    // renderer.min_u = min_u;
    // renderer.min_v = min_v;

    const float margin = resolution * 0.04f;
    renderer.set_scale((resolution - margin * 2.0f) / image_largest_range);

    const float offset_x = (resolution - image_largest_range * renderer.scale()) * 0.5f;
    renderer.set_offset(offset_x, offset_x);
    // renderer.offsetY = renderer.offsetX;

    // Draw background grid.
    renderer.draw_sub_grid(image_max_u, image_max_v, 0.1);
    renderer.draw_grid(image_max_u, image_max_v);

    // /// Draw current mesh's uv
    // status = draw_uv_edge(mesh, u_array, v_array, renderer);
    // if (!status) return status;

    for (int i = 0; i < static_cast<int>(uv_details.size()); ++i)
    {
        UVDetail& detail = uv_details[i];
        if (detail.is_valid())
        {
            std::cout << "Drawing mesh: " << i << " " << detail.mesh->absoluteName().asChar() << " !!!" << std::endl;
            draw_uv_edge(*detail.mesh, detail.u, detail.v, renderer);
    
            delete detail.mesh;
            detail.mesh = nullptr;
        }
    }

    // // Extract polygon-to-UV
    // MIntArray uv_count;
    // MIntArray uv_ids;

    // status = mesh.getAssignedUVs(uv_count, uv_ids);

    // if (!status)
    //     return status;

    // unsigned int uv_index = 0;
    // for (unsigned int face = 0; face < uv_count.length(); ++face)
    // {
    //     unsigned int count = uv_count[face];
    //     if (count < 2)
    //     {
    //         uv_index += count;
    //         continue;
    //     }

    //     for (unsigned int j = 0; j < count; ++j)
    //     {
    //         unsigned int current = uv_index + j;
    //         unsigned int next = uv_index + ((j + 1) % count);

    //         int id_a = uv_ids[current];
    //         int id_b = uv_ids[next];

    //         if (id_a < 0 || id_b < 0 || id_a >= (int)u_array.length() || id_b >= (int)u_array.length())
    //             continue;

    //         const Point a { u_array[id_a], v_array[id_a] };
    //         const Point b { u_array[id_b], v_array[id_b] };
    //         renderer.draw_uv_edge(a, b);
    //     }

    //     uv_index += count;
    // }

    /// Save image output
    if (!renderer.save(output_path))
    {
        MGlobal::displayError("Failed to save UV snapshot.");
        return MS::kFailure;
    }

    MGlobal::displayInfo(MString("UV snapshot saved: ") + output_path);
    return MS::kSuccess;
}

} // namespace Snapshot

INTERNAL_NAMESPACE_CLOSE
