#include "scene.h"

#include <string>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <variant>

#include <Eigen/Core>
#include <assimp/Importer.hpp>
#include <assimp/postprocess.h>
#include <assimp/scene.h>
#include <assimp/material.h>
#include <nlohmann/json.hpp>

#include "../utils/kinetic_state.h"
#include "../utils/logger.h"
#include "../utils/json_serialize.hpp"
#include "../utils/rendering.hpp"

namespace fs = std::filesystem;
using Eigen::Matrix4f;
using Eigen::Vector3f;
using std::chrono::steady_clock;
using std::make_unique;
using std::size_t;
using std::string;
using std::string_view;
using time_point = std::chrono::time_point<std::chrono::steady_clock>;
using duration   = std::chrono::duration<float>;
using std::chrono::duration_cast;
using std::unique_ptr;
using namespace std::chrono_literals;
using nlohmann::json;
using std::monostate;

Vector3f Scene::initial_camera_pos(5.0f, 5.0f, 5.0f);
Vector3f Scene::initial_camera_target(0.0f, 0.0f, 0.0f);

Scene::Scene() :
    selected_object(nullptr),
    main_camera(
        Vector3f(1.0f, 2.0f, 3.0f), Vector3f(0.0f, 0.0f, 0.0f), 0.1f, 1000.0f, 45.0f, 0.75f
    ),
    camera(initial_camera_pos, initial_camera_target), during_animation(false)
{
    constexpr float  far_distance = 1e3;
    constexpr size_t n_baselines  = 1'000;
    constexpr float  baseline_gap = 1.0f;
    // Simulate Workspace 使用有限范围网格，避免低俯仰展示相机下远处 1000 条线在
    // 地平线压缩成色带；普通 Layout / Model / Render 仍使用原有完整范围地板网格。
    constexpr float  workspace_grid_extent    = 14.0f;
    constexpr size_t workspace_grid_baselines = 14;

    logger = get_logger("Scene");

    logger->info("Initialize axis and ground grid");
    x_axis.name = "x Axis";
    x_axis.add_line({0.0f, 0.0f, 0.0f}, {far_distance, 0.0f, 0.0f});
    x_axis.color    = Vector3f(RGB_COLOR(226, 53, 79));
    x_axis.modified = true;
    y_axis.name = "y Axis";
    y_axis.add_line({0.0f, 0.0f, 0.0f}, {0.0f, far_distance, 0.0f});
    y_axis.color    = Vector3f(RGB_COLOR(131, 204, 6));
    y_axis.modified = true;
    z_axis.name     = "z Axis";
    z_axis.add_line({0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, far_distance});
    z_axis.color = Vector3f(RGB_COLOR(43, 134, 232));
    z_axis.modified = true;

    // 复用同一套地面网格生成逻辑构建完整网格与 Workspace 有限网格。
    auto build_ground_grid = [&](LineSet& grid, const char* name, float extent,
                                 size_t baselines) -> void {
        grid.add_line({0.0f, 0.0f, 0.0f}, {-extent, 0.0f, 0.0f});
        grid.add_line({0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, -extent});
        // Here we start from 1 to skip the baselines overlapped with axes.
        for (size_t i = 1; i < baselines; ++i) {
            grid.add_line(
                {-extent, 0.0f, -baseline_gap * i}, {extent, 0.0f, -baseline_gap * i}
            );
            grid.add_line(
                {-extent, 0.0f, baseline_gap * i}, {extent, 0.0f, baseline_gap * i}
            );
            grid.add_line(
                {-baseline_gap * i, 0.0f, -extent}, {-baseline_gap * i, 0.0f, extent}
            );
            grid.add_line(
                {baseline_gap * i, 0.0f, -extent}, {baseline_gap * i, 0.0f, extent}
            );
        }
        grid.name     = name;
        grid.color    = Vector3f(RGB_COLOR(68, 68, 68));
        grid.modified = true;
    };
    build_ground_grid(ground_grid, "Ground", far_distance, n_baselines);
    build_ground_grid(
        workspace_grid, "Workspace Grid", workspace_grid_extent, workspace_grid_baselines
    );

    highlighted_element.name      = "Highlighted Element";
    highlighted_element.modified  = true;
    highlighted_halfedge.name     = "Highlighted Halfedge";
    highlighted_halfedge.modified = true;
    picking_ray.name              = "Picking Ray";
    picking_ray.color             = default_wireframe_color;
    picking_ray.modified          = true;
    selected_element              = monostate();
    arrows.name                   = "Scene Arrows";
    arrows.color                  = highlight_wireframe_color;
    arrows.modified               = true;
    camera_wireframe.name         = "Camera Wireframe";
    camera_wireframe.color        = default_wireframe_color;
    camera_wireframe.modified     = true;
    light_indicator.name          = "Lights";
    light_indicator.positions.emplace_back(0.0f, 0.0f, 0.0f);
    light_indicator.positions.emplace_back(0.1f, 0.0f, 0.0f);
    light_indicator.positions.emplace_back(-0.1f, 0.0f, 0.0f);
    light_indicator.positions.emplace_back(0.0f, 0.1f, 0.0f);
    light_indicator.positions.emplace_back(0.0f, -0.1f, 0.0f);
    light_indicator.positions.emplace_back(0.0f, 0.0f, 0.1f);
    light_indicator.positions.emplace_back(0.0f, 0.0f, -0.1f);
    light_indicator.modified = true;
}

bool Scene::import_model(const string& file_path)
{
    fs::path path(file_path);
    string   group_name = path.stem().generic_string();
    groups.push_back(make_unique<Group>(group_name));
    Group& group   = *(groups.back());
    bool   success = group.load_models(file_path);
    if (!success) {
        logger->warn("fail to import the specified file into current scene");
        groups.erase(groups.end() - 1);
        return false;
    }
    logger->debug("group \"{}\" has beed added into the current scene", group_name);
    return true;
}

bool Scene::save(const string_view directory)
{
    logger->info("saving scene data to {}", directory);
    json     metadata = json::object();
    fs::path base_path(directory);
    if (!fs::exists(base_path)) {
        logger->info(
            "{} does not exist, a directory will be created first", base_path.generic_string()
        );
        fs::create_directory(base_path);
    }
    if (!fs::is_directory(base_path)) {
        logger->error(
            "failed to save scene data because {} is not a directory", base_path.generic_string()
        );
        return false;
    }

    logger->info("saving cameras and lights...");
    // the main (view) camera
    metadata["main_camera"] = main_camera;

    // camera
    metadata["camera"] = camera;

    // lights
    metadata["lights"] = json::array();
    for (const Light& light: lights) {
        metadata["lights"].push_back(light);
    }

    // groups (as external files and extra json)
    logger->info("saving groups...");
    metadata["groups"]    = json::array();
    size_t n_saved_groups = 0ULL;
    for (size_t i = 0; i < groups.size(); i++) {
        auto&  group          = groups[i];
        string group_filename = std::format("{:02d}_{}.obj", i, group->name);
        // save mesh and material to external obj file
        bool result = group->save_models((base_path / group_filename).generic_string());
        if (result)
            ++n_saved_groups;
        // record other attributes in json
        json group_metadata = group->dump_metadata();
        metadata["groups"].push_back({
            {"filename", group_filename},
            {"metadata", group_metadata},
        });
    }

    // write metadata to file
    logger->info("writing metadata file...");
    fs::path      metadata_path = base_path / metadata_filename;
    std::ofstream metadata_file(metadata_path);
    metadata_file << std::setw(4) << metadata;
    logger->info(
        "scene data saved, {}/{} group(s) exported as model file(s)", n_saved_groups, groups.size()
    );

    return true;
}

bool Scene::load(const string_view directory)
{
    logger->info("loading scene from {}", directory);
    fs::path base_path(directory);
    if (!fs::is_directory(base_path)) {
        logger->error("folder does not exist or path is a file");
        return false;
    }
    logger->info("reading metadata...");
    fs::path      metadata_path = base_path / "metadata.json";
    std::ifstream metadata_file(metadata_path);
    json          metadata;
    metadata_file >> metadata;
    logger->info("clearing the current scene...");
    this->clear();

    try {
        // load camera and lights
        logger->info("loading cameras and lights...");
        metadata.at("main_camera").get_to(main_camera);
        metadata.at("camera").get_to(camera);

        for (const json& light_info: metadata.at("lights")) {
            Light light(Vector3f(0, 0, 0), 0);
            light_info.get_to(light);
            lights.push_back(light);
        }

        // load groups
        logger->info("loading groups...");
        size_t n_groups_in_metadata = 0ULL;
        for (const json& group_info: metadata.at("groups")) {
            ++n_groups_in_metadata;
            string group_filename = group_info.at("filename");
            json   group_metadata = group_info.at("metadata");
            if (import_model((base_path / group_filename).generic_string())) {
                unique_ptr<Group>& imported_group = groups.back();
                imported_group->load_metadata(group_metadata);
            } else {
                logger->warn("failed to import file {} as a group", group_filename);
            }
        }
        logger->info(
            "scene loaded, {}/{} group(s) imported", this->groups.size(), n_groups_in_metadata
        );
    } catch (std::exception const& e) {
        logger->error("failed to load scene because: {}", e.what());
        this->clear();
        logger->info("clear scene to avoid data corruption");
        return false;
    }

    return true;
}

void Scene::clear()
{
    groups.clear();
    selected_object = nullptr;
    camera          = Camera(initial_camera_pos, initial_camera_target);
    lights.clear();
    halfedge_mesh    = nullptr;
    during_animation = false;
    all_objects.clear();
}

void Scene::start_simulation()
{
    if (during_animation) {
        return;
    }
    all_objects.clear();
    for_each_object([this](Object& object) -> void {
        object.backup     = {object.center, object.velocity, object.force / object.mass};
        object.prev_state = object.backup;
        all_objects.push_back(&object);
    });
    during_animation = true;
    last_update      = steady_clock::now();
}

void Scene::stop_simulation()
{
    during_animation = false;
}

void Scene::reset_simulation()
{
    if (during_animation) {
        stop_simulation();
    }
    for_each_object([](Object& object) -> void {
        object.center   = object.backup.position;
        object.velocity = object.backup.velocity;
    });
}

bool Scene::check_during_simulation()
{
    return during_animation;
}

void Scene::simulation_update()
{
    if (!during_animation) {
        return;
    }
    // 固定步长推进物体运动学状态：把自上次更新以来的真实经过时间按 time_step 切分，
    // 每一步调用 Object::update；单帧最多补 8 步，避免卡顿后出现无限追赶。
    const time_point now            = steady_clock::now();
    const float      elapsed_seconds = duration_cast<duration>(now - last_update).count();
    if (!std::isfinite(elapsed_seconds) || elapsed_seconds < 0.0f) {
        last_update = now;
        return;
    }
    const float step =
        (std::isfinite(time_step) && time_step > 0.0f) ? time_step : (1.0f / 30.0f);
    constexpr int max_steps_per_frame = 8;

    all_objects.clear();
    for_each_object([this](Object& object) -> void { all_objects.push_back(&object); });

    float remaining = elapsed_seconds;
    int   steps     = 0;
    while (remaining + 1e-6f >= step && steps < max_steps_per_frame) {
        for (Object* object: all_objects) {
            if (object != nullptr) {
                object->update(all_objects);
            }
        }
        remaining -= step;
        ++steps;
    }
    if (steps > 0) {
        if (steps >= max_steps_per_frame) {
            last_update = now;
        } else {
            last_update += duration_cast<steady_clock::duration>(
                duration(step * static_cast<float>(steps))
            );
        }
    }
}
