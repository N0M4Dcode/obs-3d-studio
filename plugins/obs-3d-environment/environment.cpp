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
	vec4 position{};
	vec4 angles{}; // XYZ Euler angles in radians
	vec4 size{};   // xyz full dimensions, w enabled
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
	int tool = 0, drag = -1;
	float dirX = 0, dirY = 0, speed = 0;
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
		vec4_set(&c.objects[i].position, n("x", -15, 15), n("y", -5, 15), n("z", -15, 15), 0);
		vec4_set(&c.objects[i].angles, n("pitch", -180, 180) * radians, n("yaw", -180, 180) * radians,
			 n("roll", -180, 180) * radians, 0);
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
Point local(Point p, const vec4 &angles)
{
	// Invert the X, Y, Z Euler rotation used for the surface normals.
	float s = std::sin(angles.z), c = std::cos(angles.z);
	p = rotate({p.x * c + p.y * s, p.y * c - p.x * s, p.z}, -angles.y);
	s = std::sin(angles.x);
	c = std::cos(angles.x);
	return {p.x, p.y * c + p.z * s, p.z * c - p.y * s};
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
// Project the pivot and camera-space derivatives once for drawing and picking.
struct V2 {
	float x, y;
	V2 operator+(V2 b) const { return {x + b.x, y + b.y}; }
	V2 operator-(V2 b) const { return {x - b.x, y - b.y}; }
	V2 operator*(float k) const { return {x * k, y * k}; }
	float dot(V2 b) const { return x * b.x + y * b.y; }
	float length() const { return std::hypot(x, y); }
	V2 unit() const { return *this * (1.f / std::max(0.001f, length())); }
};
struct Handles {
	V2 pivot{}, axis[3]{}, u[3]{}, v[3]{};
	bool visible = false;
	Handles(const Configuration &c, int index, int tool)
	{
		if (index < 0 || !c.objects[index].size.w) {
			return;
		}
		auto obj = c.objects[index];
		auto p = obj.position, a = c.direction;
		float sy = std::sin(a.x), cy = std::cos(a.x), sp = std::sin(a.y), cp = std::cos(a.y);
		auto view = [&](Point q) {
			float z = sy * q.x + cy * q.z;
			return Point{cy * q.x - sy * q.z, cp * q.y - sp * z, cp * z + sp * q.y};
		};
		auto center = view({p.x - c.camera.x, p.y - c.camera.y, p.z - c.camera.z});
		if (center.z < 0.05f) {
			return;
		}
		visible = true;
		float f = height / (2 * a.z * center.z);
		pivot = {width / 2 + center.x * f, height / 2 - center.y * f};
		auto project = [&](Point q) {
			auto d = view(q);
			return V2{d.x - center.x * d.z / center.z, -d.y + center.y * d.z / center.z};
		};
		Point basis[3] = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}};
		auto angles = obj.angles;
		auto rz = [&](Point q) {
			float s = std::sin(angles.z), k = std::cos(angles.z);
			return Point{k * q.x - s * q.y, s * q.x + k * q.y, q.z};
		};
		if (tool == INTERACT_ALT_KEY) {
			float s = std::sin(angles.x), k = std::cos(angles.x);
			for (auto &b : basis) {
				b = rz(rotate({b.x, k * b.y - s * b.z, s * b.y + k * b.z}, angles.y));
			}
		}
		for (int i = 0; i < 3; i++) {
			axis[i] = project(basis[i]) * f;
			if (axis[i].length() < 0.01f) {
				axis[i] = {0, 1};
			}
			auto ring = [&](Point b) {
				return project(i == 0   ? rz(rotate(b, angles.y))
					       : i == 1 ? rz(b)
							: b) *
				       float(178 + 18 * i);
			};
			u[i] = ring(basis[(i + 1) % 3]);
			v[i] = ring(basis[(i + 2) % 3]);
		}
	}
	template<class Func> void segments(int i, int tool, Func fn) const
	{
		if (tool != INTERACT_CONTROL_KEY) {
			auto d = axis[i].unit();
			fn(pivot + d * 20, pivot + d * 211);
			return;
		}
		V2 prev = pivot + u[i];
		for (int j = 1; j <= 80; j++) {
			float t = j * 4.5f * radians;
			V2 next = pivot + u[i] * std::cos(t) + v[i] * std::sin(t);
			fn(prev, next);
			prev = next;
		}
	}
};
void draw_handles(void *data, calldata_t *)
{
	auto &env = *static_cast<Environment *>(data);
	std::unique_lock<std::mutex> lock(env.mutex);
	int tool = env.tool, active = env.drag;
	Handles h(env.configuration, env.selected, tool);
	lock.unlock();
	if (!h.visible) {
		return;
	}
	auto *effect = obs_get_base_effect(OBS_EFFECT_SOLID);
	auto *color = gs_effect_get_param_by_name(effect, "color");
	const uint32_t colours[] = {0xff5050ff, 0xff67ed66, 0xffffa246};
	auto tri = [](V2 a, V2 b, V2 c) {
		gs_vertex2f(a.x, a.y);
		gs_vertex2f(b.x, b.y);
		gs_vertex2f(c.x, c.y);
	};
	for (int i = 0; i < 3; i++) {
		vec4 tint;
		vec4_from_rgba(&tint, i == active ? 0xff65eaff : colours[i]);
		gs_effect_set_vec4(color, &tint);
		while (gs_effect_loop(effect, "Solid")) {
			gs_render_start(true);
			h.segments(i, tool, [&](V2 a, V2 b) {
				V2 d = (b - a).unit(), n = {-d.y, d.x};
				V2 off = n * 5;
				tri(a - off, a + off, b + off);
				tri(a - off, b + off, b - off);
				if (tool == INTERACT_NONE) {
					tri(b + d * 19, b - d * 21 + n * 20, b - d * 21 - n * 20);
				} else if (tool == INTERACT_ALT_KEY) {
					V2 x{16, 0}, y{0, 16};
					tri(b - x - y, b + x - y, b + x + y);
					tri(b - x - y, b + x + y, b - x + y);
				}
			});
			gs_render_stop(GS_TRIS);
		}
	}
}
void set_tool(void *data, calldata_t *args)
{
	auto &env = *static_cast<Environment *>(data);
	std::lock_guard<std::mutex> lock(env.mutex);
	env.tool = int(calldata_int(args, "tool"));
	env.drag = -1;
}
void click(void *data, const obs_mouse_event *e, int32_t button, bool up, uint32_t)
{
	auto &env = *static_cast<Environment *>(data);
	if (button != MOUSE_LEFT) {
		return;
	}
	std::lock_guard<std::mutex> lock(env.mutex);
	env.drag = -1;
	if (up) {
		return;
	}
	const auto &c = env.configuration;
	Handles h(c, env.selected, env.tool);
	if (h.visible) {
		V2 pointer{float(e->x), float(e->y)};
		float best = 25;
		for (int i = 0; i < 3; i++) {
			h.segments(i, env.tool, [&](V2 a, V2 b) {
				auto d = b - a;
				float t = std::clamp((pointer - a).dot(d) / std::max(0.001f, d.dot(d)), 0.f, 1.f);
				float dist = (pointer - a - d * t).length();
				if (dist < best) {
					best = dist;
					env.drag = i;
					auto dir = d.unit();
					env.dirX = dir.x;
					env.dirY = dir.y;
					env.speed = 1.f / std::max(42.f, h.axis[i].length());
				}
			});
		}
		if (env.drag >= 0) {
			env.start = *e;
			env.initial = c;
			return;
		}
	}
	env.selected = -1;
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
		float t = hit(local({o.x - p.x, o.y - p.y, o.z - p.z}, c.objects[i].angles),
			      local(d, c.objects[i].angles), {s.x, s.y, s.z});
		if (t < nearest) {
			nearest = t;
			env.selected = i;
		}
	}
}
void move_object(void *data, const obs_mouse_event *e, bool leave)
{
	auto &env = *static_cast<Environment *>(data);
	std::unique_lock<std::mutex> lock(env.mutex);
	if (leave) {
		env.drag = -1;
	}
	int i = env.drag;
	if (i < 0 || env.selected < 0) {
		return;
	}
	auto obj = env.initial.objects[env.selected];
	float delta = (e->x - env.start.x) * env.dirX + (e->y - env.start.y) * env.dirY;
	const char *position[] = {"x", "y", "z"}, *angle[] = {"pitch", "yaw", "roll"},
		   *size[] = {"width", "height", "depth"};
	const char *name = position[i];
	float value = std::clamp(obj.position.ptr[i] + delta * env.speed, i == 1 ? -5.f : -15.f, 15.f);
	if (env.tool == INTERACT_CONTROL_KEY) {
		name = angle[i];
		value = std::remainder(obj.angles.ptr[i] / radians + delta * 0.30f, 360.f);
	} else if (env.tool == INTERACT_ALT_KEY) {
		name = size[i];
		value = std::clamp(obj.size.ptr[i] + delta * env.speed * 2, 0.05f, 15.f);
	}
	auto setting = key(env.selected, name);
	lock.unlock();
	auto *changes = obs_data_create();
	obs_data_set_double(changes, setting.c_str(), value);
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
		add("pitch", "RotationX", -180, 180, 1);
		add("yaw", "RotationY", -180, 180, 1);
		add("roll", "RotationZ", -180, 180, 1);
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
	proc_handler_add(obs_source_get_proc_handler(source), "void room_handles()", draw_handles, environment);
	proc_handler_add(obs_source_get_proc_handler(source), "void room_tool(int tool)", set_tool, environment);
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
		set(key(i, "angles").c_str(), c.objects[i].angles);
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
