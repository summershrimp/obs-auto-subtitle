#include <QCoreApplication>
#include <QThread>
#include <array>
#include <atomic>
#include <thread>
#include <cstdio>
#include <cstring>
#include <functional>

#include <obs.h>
#include <util/platform.h>

namespace {
constexpr const char *filter_id = "autosub_filter";
constexpr const char *provider_key = "autosub_filter_sp";
constexpr const char *target_key = "autosub_filter_target_source";
constexpr const char *endpoint_key = "autosub_filter_funasr_endpoint";
constexpr const char *text_name = "OBS 33 subtitle smoke test";

const char *source_name(void *) { return "Smoke test source"; }
void *create_source(obs_data_t *, obs_source_t *source) { return source; }
void destroy_source(void *) {}
uint32_t source_extent(void *) { return 32; }

void register_source(const char *id, uint32_t flags, uint32_t version)
{
	obs_source_info info = {};
	info.id = id;
	info.type = OBS_SOURCE_TYPE_INPUT;
	info.output_flags = flags;
	info.version = version;
	info.get_name = source_name;
	info.create = create_source;
	info.destroy = destroy_source;
	if (flags & OBS_SOURCE_VIDEO) {
		info.get_width = source_extent;
		info.get_height = source_extent;
	}
	obs_register_source(&info);
}

bool wait_until(const std::function<bool()> &predicate, int max_ms)
{
	for (int elapsed = 0; elapsed < max_ms; elapsed += 10) {
		QCoreApplication::processEvents();
		if (predicate())
			return true;
		QThread::msleep(10);
	}
	return false;
}

bool is_text(obs_source_t *source, const char *expected)
{
	obs_data_t *settings = obs_source_get_settings(source);
	const bool matches = std::strcmp(obs_data_get_string(settings, "text"), expected) == 0;
	obs_data_release(settings);
	return matches;
}

bool list_contains(obs_property_t *property, const char *expected)
{
	if (!property)
		return false;
	for (size_t i = 0; i < obs_property_list_item_count(property); ++i) {
		if (std::strcmp(obs_property_list_item_string(property, i), expected) == 0)
			return true;
	}
	return false;
}

bool test(const char *module_path, const char *data_path, const char *graphics_module, const char *endpoint)
{
	obs_module_t *module = nullptr;
	if (obs_open_module(&module, module_path, data_path) != MODULE_SUCCESS || !obs_init_module(module)) {
		std::fprintf(stderr, "Failed to load the OBS module\n");
		return false;
	}
	if (std::strcmp(obs_get_version_string(), "33.0.3") != 0) {
		std::fprintf(stderr, "Expected OBS 33.0.3, got %s\n", obs_get_version_string());
		return false;
	}

	obs_video_info video = {};
	video.graphics_module = graphics_module;
	video.fps_num = 30;
	video.fps_den = 1;
	video.base_width = video.output_width = 320;
	video.base_height = video.output_height = 240;
	video.output_format = VIDEO_FORMAT_NV12;
	video.colorspace = VIDEO_CS_709;
	video.range = VIDEO_RANGE_PARTIAL;
	video.scale_type = OBS_SCALE_BILINEAR;
	const obs_audio_info audio_info = {48000, SPEAKERS_MONO};
	if (obs_reset_video(&video) != OBS_VIDEO_SUCCESS || !obs_reset_audio(&audio_info)) {
		std::fprintf(stderr, "Failed to initialize OBS audio/video\n");
		return false;
	}

	// Version 99 simulates a future versioned Text source. This must still
	// appear in the dropdown even though the exact version is not enumerated.
	register_source("text_ft2_source", OBS_SOURCE_VIDEO, 99);
	register_source("smoke_mic", OBS_SOURCE_AUDIO, 0);
	obs_source_t *text = obs_source_create("text_ft2_source_v99", text_name, nullptr, nullptr);
	obs_source_t *mic = obs_source_create("smoke_mic", "Synthetic microphone", nullptr, nullptr);
	if (!text || !mic || std::strcmp(obs_source_get_unversioned_id(text), "text_ft2_source") != 0) {
		std::fprintf(stderr, "Failed to create test sources\n");
		obs_source_release(text);
		obs_source_release(mic);
		return false;
	}
	obs_set_output_source(0, mic);
	obs_properties_t *properties = obs_get_source_properties(filter_id);
	bool success = properties &&
		list_contains(obs_properties_get(properties, target_key), text_name) &&
		!list_contains(obs_properties_get(properties, target_key), "Synthetic microphone");
	obs_properties_destroy(properties);

	obs_data_t *settings = obs_data_create();
	obs_data_set_int(settings, provider_key, 5); // FunASR
	obs_data_set_string(settings, target_key, text_name);
	obs_data_set_string(settings, endpoint_key, endpoint);
	obs_source_t *filter = obs_source_create_private(filter_id, "Subtitle smoke", settings);
	obs_data_release(settings);
	if (filter) {
		obs_source_filter_add(mic, filter);
		const char *transcript = "OBS smoke test: 字幕";
		// Let a video tick resolve the target before the mock's first result.
		wait_until([] { return false; }, 150);
		std::atomic<bool> stop{false};
		std::thread audio_thread([&] {
			std::array<float, 480> samples;
			samples.fill(0.25f); // 10 ms fixed mono input at 48 kHz
			while (!stop.load()) {
				obs_source_audio audio = {};
				audio.data[0] = reinterpret_cast<const uint8_t *>(samples.data());
				audio.frames = samples.size();
				audio.speakers = SPEAKERS_MONO;
				audio.format = AUDIO_FORMAT_FLOAT_PLANAR;
				audio.samples_per_sec = 48000;
				audio.timestamp = os_gettime_ns();
				obs_source_output_audio(mic, &audio);
				QThread::msleep(10);
			}
		});
		const bool transcript_received = wait_until([&] { return is_text(text, transcript); }, 5000);
		stop.store(true);
		audio_thread.join();
		success = success && transcript_received;
		if (!transcript_received)
			std::fprintf(stderr, "Mock FunASR transcript did not reach the OBS Text source\n");
		obs_source_filter_remove(mic, filter);
		obs_source_release(filter);
	} else {
		success = false;
		std::fprintf(stderr, "OBS did not create the subtitle filter\n");
	}
	obs_set_output_source(0, nullptr);
	obs_source_release(mic);
	obs_source_release(text);
	return success;
}
}

int main(int argc, char **argv)
{
	QCoreApplication application(argc, argv);
	if (argc != 5)
		return 2;
	if (!obs_startup("en-US", nullptr, nullptr))
		return 3;
	const bool ok = test(argv[1], argv[2], argv[3], argv[4]);
	obs_shutdown();
	if (ok)
		std::puts("PASS: OBS 33.0.3 module, versioned Text source, 48 kHz audio to FunASR, transcript and teardown");
	return ok ? 0 : 1;
}
