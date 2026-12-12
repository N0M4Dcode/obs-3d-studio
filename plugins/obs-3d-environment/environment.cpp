// SPDX-License-Identifier: GPL-2.0-or-later
// OBS 3D Studio environment prototype, 2026-12-10.
#include <obs-module.h>
#include <graphics/vec4.h>
#include <algorithm>
#include <cmath>
#include <mutex>
#include <string>

OBS_DECLARE_MODULE()
OBS_MODULE_USE_DEFAULT_LOCALE("obs-3d-environment", "en-US")
MODULE_EXPORT const char *obs_module_description(void)
{
	return "OBS 3D Studio: editable primitive environments";
}

namespace {
constexpr float radians = 0.017453292519943295f;
constexpr uint32_t width = 1920;
constexpr uint32_t height = 1080;
struct Object {
	vec4 position{}; // xyz centre, w yaw in radians
	vec4 size{};     // xyz full dimensions, w enabled
	vec4 color{};
};
struct Configuration {
	vec4 camera{};
	vec4 direction{}; // yaw, pitch, tan(vertical fov / 2), aspect
	vec4 room{};      // width, height, depth, ambient
	vec4 light{};
	vec4 wall{};
	vec4 floor{};
	Object objects[3];
};
struct Environment {
	std::mutex mutex;
	obs_source_t *source = nullptr;
	Configuration initial{};
	obs_mouse_event start{};
	int selected = -1;
	float distance = 0;
	Configuration configuration{};
	gs_effect_t *effect = nullptr;
};

std::string key(int index, const char *suffix)
{
	return "object" + std::to_string(index + 1) + "_" + suffix;
}
float number(obs_data_t *settings, const char *name, float low, float high)
{
	const double value = obs_data_get_double(settings, name);
	return std::isfinite(value) ? std::clamp(static_cast<float>(value), low, high) : low;
}
void color(obs_data_t *settings, const char *name, vec4 &result)
{
	vec4_from_rgba(&result, static_cast<uint32_t>(obs_data_get_int(settings, name)) | 0xff000000);
}
void update(void *data, obs_data_t *settings)
{
	auto *environment = static_cast<Environment *>(data);
	Configuration c{};
	vec4_set(&c.camera, number(settings, "camera_x", -30, 30), number(settings, "camera_y", -10, 20),
		 number(settings, "camera_z", -30, 30), 0);
	vec4_set(&c.direction, number(settings, "camera_yaw", -180, 180) * radians,
		 number(settings, "camera_pitch", -89, 89) * radians,
		 std::tan(number(settings, "camera_fov", 20, 110) * radians / 2), float(width) / height);
	vec4_set(&c.room, number(settings, "room_width", 4, 30), number(settings, "room_height", 2, 15),
		 number(settings, "room_depth", 4, 30), number(settings, "ambient", 0.05f, 1));
	vec4_set(&c.light, number(settings, "light_x", -20, 20), number(settings, "light_y", 0.1f, 20),
		 number(settings, "light_z", -20, 20), number(settings, "light_intensity", 0, 2));
	color(settings, "wall_color", c.wall);
	color(settings, "floor_color", c.floor);
	for (int i = 0; i < 3; ++i) {
		auto n = [&](const char *s, float lo, float hi) {
			return number(settings, key(i, s).c_str(), lo, hi);
		};
		vec4_set(&c.objects[i].position, n("x", -15, 15), n("y", -5, 15), n("z", -15, 15),
			 n("yaw", -180, 180) * radians);
		vec4_set(&c.objects[i].size, n("width", 0.05f, 15), n("height", 0.05f, 15), n("depth", 0.05f, 15),
			 obs_data_get_bool(settings, key(i, "enabled").c_str()) ? 1.0f : 0.0f);
		color(settings, key(i, "color").c_str(), c.objects[i].color);
	}
	std::lock_guard<std::mutex> lock(environment->mutex);
	environment->configuration = c;
}
// Match the perspective projection and rotated slabs in environment.effect.
struct Point {
	float x, y, z;
};
Point ray(const Configuration &c, const obs_mouse_event &e)
{
	auto a = c.direction;
	float u = (2.f * e.x / width - 1) * a.w * a.z, v = (1 - 2.f * e.y / height) * a.z;
	float f = std::cos(a.y) - v * std::sin(a.y);
	return {f * std::sin(a.x) + u * std::cos(a.x), std::sin(a.y) + v * std::cos(a.y),
		f * std::cos(a.x) - u * std::sin(a.x)};
}
Point rotate(Point p, float angle)
{
	float s = std::sin(angle), c = std::cos(angle);
	return {p.x * c + p.z * s, p.y, p.z * c - p.x * s};
}
float hit(Point o, Point d, Point size)
{
	float near_t = -10000, far_t = 10000;
	auto slab = [&](float p, float v, float extent) {
		extent *= 0.5f;
		if (std::abs(v) < 1.e-6f) {
			return std::abs(p) <= extent;
		}
		float a = (-extent - p) / v, b = (extent - p) / v;
		near_t = std::max(near_t, std::min(a, b));
		far_t = std::min(far_t, std::max(a, b));
		return far_t >= std::max(near_t, 0.001f);
	};
	if (!slab(o.x, d.x, size.x) || !slab(o.y, d.y, size.y) || !slab(o.z, d.z, size.z)) {
		return 10000;
	}
	return near_t > 0.001f ? near_t : far_t;
}
void click(void *data, const obs_mouse_event *e, int32_t button, bool up, uint32_t)
{
	auto &env = *static_cast<Environment *>(data);
	if (button != MOUSE_LEFT) {
		return;
	}
	env.selected = -1;
	if (up) {
		return;
	}
	std::lock_guard<std::mutex> lock(env.mutex);
	const auto &c = env.configuration;
	auto d = ray(c, *e);
	auto o = c.camera, r = c.room;
	float nearest = hit({o.x, o.y + 0.1f, o.z}, d, {r.x, 0.2f, r.z});
	nearest = std::min(nearest, hit({o.x, o.y - r.y / 2, o.z - r.z / 2}, d, {r.x, r.y, 0.2f}));
	for (float side : {-0.5f, 0.5f}) {
		nearest = std::min(nearest, hit({o.x - side * r.x, o.y - r.y / 2, o.z}, d, {0.2f, r.y, r.z}));
	}
	for (int i = 0; i < 3; i++) {
		auto p = c.objects[i].position, s = c.objects[i].size;
		if (!s.w) {
			continue;
		}
		float t = hit(rotate({o.x - p.x, o.y - p.y, o.z - p.z}, -p.w), rotate(d, -p.w), {s.x, s.y, s.z});
		if (t < nearest) {
			nearest = t;
			env.selected = i;
		}
	}
	env.start = *e;
	env.initial = c;
	env.distance = nearest;
}
void move_object(void *data, const obs_mouse_event *e, bool leave)
{
	auto &env = *static_cast<Environment *>(data);
	if (leave) {
		env.selected = -1;
		return;
	}
	int i = env.selected;
	if (i < 0) {
		return;
	}
	const auto &c = env.initial;
	auto p = c.objects[i].position, s = c.objects[i].size;
	float dx = float(e->x - env.start.x), dy = float(env.start.y - e->y);
	auto *changes = obs_data_create();
	auto set = [&](const char *name, float value) {
		obs_data_set_double(changes, key(i, name).c_str(), value);
	};
	if (env.start.modifiers & INTERACT_CONTROL_KEY) {
		set("yaw", std::remainder(p.w / radians + dx * 0.25f, 360.f));
	} else if (env.start.modifiers & INTERACT_ALT_KEY) {
		float scale = std::clamp(std::exp(dy / 300.f), 0.05f / std::min({s.x, s.y, s.z}),
					 15.f / std::max({s.x, s.y, s.z}));
		set("width", s.x * scale);
		set("height", s.y * scale);
		set("depth", s.z * scale);
		set("y", std::clamp(p.y + s.y * (scale - 1) / 2, -5.f, 15.f));
	} else if (env.start.modifiers & INTERACT_SHIFT_KEY) {
		set("y", std::clamp(p.y + dy * 2 * c.direction.z * env.distance / height, -5.f, 15.f));
	} else {
		// Intersect the new pointer ray with the horizontal plane through the grab point.
		auto a = ray(c, env.start), b = ray(c, *e);
		if (a.y * b.y > 0 && std::abs(b.y) > 0.001f) {
			float t = env.distance * a.y / b.y;
			set("x", std::clamp(p.x + b.x * t - a.x * env.distance, -15.f, 15.f));
			set("z", std::clamp(p.z + b.z * t - a.z * env.distance, -15.f, 15.f));
		}
	}
	obs_source_update(env.source, changes);
	obs_data_release(changes);
}
void defaults(obs_data_t *s)
{
	obs_data_set_default_double(s, "camera_x", 0);
	obs_data_set_default_double(s, "camera_y", 2.5);
	obs_data_set_default_double(s, "camera_z", -7);
	obs_data_set_default_double(s, "camera_yaw", 0);
	obs_data_set_default_double(s, "camera_pitch", -8);
	obs_data_set_default_double(s, "camera_fov", 55);
	obs_data_set_default_double(s, "room_width", 12);
	obs_data_set_default_double(s, "room_height", 6);
	obs_data_set_default_double(s, "room_depth", 14);
	obs_data_set_default_double(s, "ambient", 0.3);
	obs_data_set_default_double(s, "light_x", -3);
	obs_data_set_default_double(s, "light_y", 5);
	obs_data_set_default_double(s, "light_z", -2);
	obs_data_set_default_double(s, "light_intensity", 0.9);
	obs_data_set_default_int(s, "wall_color", 0xff382b20);
	obs_data_set_default_int(s, "floor_color", 0xff241c16);
	const float positions[3][3] = {{-2.5f, 1.0f, 1.5f}, {2.3f, 0.7f, 0.5f}, {0.0f, 0.4f, 3.5f}};
	const uint32_t colors[3] = {0xffdbb440, 0xffc05b94, 0xff6ec4dd};
	for (int i = 0; i < 3; ++i) {
		obs_data_set_default_bool(s, key(i, "enabled").c_str(), true);
		obs_data_set_default_double(s, key(i, "x").c_str(), positions[i][0]);
		obs_data_set_default_double(s, key(i, "y").c_str(), positions[i][1]);
		obs_data_set_default_double(s, key(i, "z").c_str(), positions[i][2]);
		obs_data_set_default_double(s, key(i, "width").c_str(), i == 2 ? 4.0 : 1.8);
		obs_data_set_default_double(s, key(i, "height").c_str(), positions[i][1] * 2);
		obs_data_set_default_double(s, key(i, "depth").c_str(), i == 2 ? 1.0 : 1.8);
		obs_data_set_default_double(s, key(i, "yaw").c_str(), i == 0 ? -20 : 15);
		obs_data_set_default_int(s, key(i, "color").c_str(), colors[i]);
	}
}
void slider(obs_properties_t *p, const char *name, const char *label, double lo, double hi, double step)
{
	obs_properties_add_float_slider(p, name, obs_module_text(label), lo, hi, step);
}
obs_properties_t *properties(void *)
{
	auto *p = obs_properties_create();
	obs_properties_add_text(p, "help", obs_module_text("Help"), OBS_TEXT_INFO);
	auto *camera = obs_properties_create();
	slider(camera, "camera_x", "CameraX", -30, 30, 0.1);
	slider(camera, "camera_y", "CameraY", -10, 20, 0.1);
	slider(camera, "camera_z", "CameraZ", -30, 30, 0.1);
	slider(camera, "camera_yaw", "Yaw", -180, 180, 1);
	slider(camera, "camera_pitch", "Pitch", -89, 89, 1);
	slider(camera, "camera_fov", "FOV", 20, 110, 1);
	obs_properties_add_group(p, "camera_group", obs_module_text("Camera"), OBS_GROUP_NORMAL, camera);
	auto *room = obs_properties_create();
	slider(room, "room_width", "Width", 4, 30, 0.1);
	slider(room, "room_height", "Height", 2, 15, 0.1);
	slider(room, "room_depth", "Depth", 4, 30, 0.1);
	obs_properties_add_color(room, "wall_color", obs_module_text("WallColor"));
	obs_properties_add_color(room, "floor_color", obs_module_text("FloorColor"));
	obs_properties_add_group(p, "room_group", obs_module_text("Room"), OBS_GROUP_NORMAL, room);
	auto *light = obs_properties_create();
	slider(light, "ambient", "Ambient", 0.05, 1, 0.05);
	slider(light, "light_x", "LightX", -20, 20, 0.1);
	slider(light, "light_y", "LightY", 0.1, 20, 0.1);
	slider(light, "light_z", "LightZ", -20, 20, 0.1);
	slider(light, "light_intensity", "Intensity", 0, 2, 0.05);
	obs_properties_add_group(p, "light_group", obs_module_text("Lighting"), OBS_GROUP_NORMAL, light);
	for (int i = 0; i < 3; ++i) {
		auto *object = obs_properties_create();
		const auto add = [&](const char *s, const char *label, double lo, double hi, double step) {
			slider(object, key(i, s).c_str(), label, lo, hi, step);
		};
		add("x", "X", -15, 15, 0.1);
		add("y", "Y", -5, 15, 0.1);
		add("z", "Z", -15, 15, 0.1);
		add("width", "Width", 0.05, 15, 0.05);
		add("height", "Height", 0.05, 15, 0.05);
		add("depth", "Depth", 0.05, 15, 0.05);
		add("yaw", "Yaw", -180, 180, 1);
		obs_properties_add_color(object, key(i, "color").c_str(), obs_module_text("Color"));
		const std::string label = std::string(obs_module_text("Object")) + " " + std::to_string(i + 1);
		obs_properties_add_group(p, key(i, "enabled").c_str(), label.c_str(), OBS_GROUP_CHECKABLE, object);
	}
	return p;
}
void *create(obs_data_t *settings, obs_source_t *source)
{
	auto *environment = new Environment;
	environment->source = source;
	char *path = obs_module_file("environment.effect");
	char *error = nullptr;
	obs_enter_graphics();
	if (path) {
		environment->effect = gs_effect_create_from_file(path, &error);
	}
	obs_leave_graphics();
	bfree(path);
	if (!environment->effect) {
		blog(LOG_ERROR, "[obs-3d-environment] Shader creation failed: %s",
		     error ? error : "missing effect file");
		bfree(error);
		delete environment;
		return nullptr;
	}
	bfree(error);
	update(environment, settings);
	return environment;
}
void destroy(void *data)
{
	auto *environment = static_cast<Environment *>(data);
	obs_enter_graphics();
	gs_effect_destroy(environment->effect);
	obs_leave_graphics();
	delete environment;
}
void render(void *data, gs_effect_t *)
{
	auto *environment = static_cast<Environment *>(data);
	Configuration c;
	{
		std::lock_guard<std::mutex> lock(environment->mutex);
		c = environment->configuration;
	}
	auto set = [&](const char *name, const vec4 &value) {
		gs_effect_set_vec4(gs_effect_get_param_by_name(environment->effect, name), &value);
	};
	set("camera", c.camera);
	set("camera_direction", c.direction);
	set("room", c.room);
	set("light", c.light);
	set("wall_color", c.wall);
	set("floor_color", c.floor);
	for (int i = 0; i < 3; ++i) {
		set(key(i, "position").c_str(), c.objects[i].position);
		set(key(i, "size").c_str(), c.objects[i].size);
		set(key(i, "color").c_str(), c.objects[i].color);
	}
	const bool previous_srgb = gs_framebuffer_srgb_enabled();
	gs_enable_framebuffer_srgb(false);
	while (gs_effect_loop(environment->effect, "Draw")) {
		gs_draw_sprite(nullptr, 0, width, height);
	}
	gs_enable_framebuffer_srgb(previous_srgb);
}
} // namespace

bool obs_module_load(void)
{
	obs_source_info info{};
	info.id = "obs_3d_environment";
	info.type = OBS_SOURCE_TYPE_INPUT;
	info.output_flags = OBS_SOURCE_VIDEO | OBS_SOURCE_CUSTOM_DRAW | OBS_SOURCE_INTERACTION;
	info.mouse_click = click;
	info.mouse_move = move_object;
	info.get_name = [](void *) {
		return obs_module_text("SourceName");
	};
	info.create = create;
	info.destroy = destroy;
	info.update = update;
	info.get_defaults = defaults;
	info.get_properties = properties;
	info.video_render = render;
	info.get_width = [](void *) {
		return width;
	};
	info.get_height = [](void *) {
		return height;
	};
	info.icon_type = OBS_ICON_TYPE_COLOR;
	obs_register_source(&info);
	return true;
}
