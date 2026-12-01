extends SceneTree
## CI bench: load the extension, a whisper model and a 16 kHz mono 16-bit WAV, transcribe it --runs times.
##   godot --headless --path ci/bench -s bench.gd -- --model=res://model.bin --wav=res://jfk.wav --runs=3 --lang=1 \
##       [--ctx=512] [--threads=8]
## Prints one [BENCH] line per run and exits 1 if the class is missing or nothing was recognised.

func _initialize() -> void:
	var model: String = "res://model.bin"
	var wav: String = "res://jfk.wav"
	var runs: int = 3
	var lang: int = 1  # SpeechToText.Language: 0 Auto, 1 English, 5 Russian
	var ctx: int = 0
	var threads: int = 0  # SpeechToText.n_threads; 0 — whisper default, min(4, hardware threads)
	for arg: String in OS.get_cmdline_user_args():
		if arg.begins_with("--model="):
			model = arg.trim_prefix("--model=")
		elif arg.begins_with("--wav="):
			wav = arg.trim_prefix("--wav=")
		elif arg.begins_with("--runs="):
			runs = maxi(arg.trim_prefix("--runs=").to_int(), 1)
		elif arg.begins_with("--lang="):
			lang = arg.trim_prefix("--lang=").to_int()
		elif arg.begins_with("--ctx="):
			ctx = arg.trim_prefix("--ctx=").to_int()
		elif arg.begins_with("--threads="):
			threads = arg.trim_prefix("--threads=").to_int()
	if not ClassDB.class_exists(&"SpeechToText"):
		printerr("[BENCH] FAIL: no SpeechToText class — the extension did not load")
		quit(1)
		return
	ProjectSettings.set_setting("audio/input/transcribe/use_gpu", false)
	var t0: int = Time.get_ticks_msec()
	var stt: Object = ClassDB.instantiate(&"SpeechToText")
	stt.set(&"language", lang)
	if threads > 0:
		stt.set(&"n_threads", threads)
	stt.set(&"language_model", load(model))
	print("[BENCH] model %s loaded in %d ms on %s, %d hardware threads, n_threads %d, audio_ctx %d" % [
		model.get_file(), Time.get_ticks_msec() - t0, OS.get_processor_name(), OS.get_processor_count(),
		int(stt.get(&"n_threads")), ctx])
	var pcm: PackedFloat32Array = _pcm(wav)
	var text: String = ""
	var worst: int = 0
	for i: int in runs:
		var t: int = Time.get_ticks_msec()
		var out: Array = stt.call(&"transcribe", pcm, "", ctx)
		var ms: int = Time.get_ticks_msec() - t
		worst = maxi(worst, ms)
		text = String(out[0]).strip_edges() if not out.is_empty() else ""
		print("[BENCH] run %d: %d ms for %.1f s of audio — «%s»" % [i + 1, ms, pcm.size() / 16000.0, text])
	print("[BENCH] worst %d ms" % worst)
	(stt as Node).free()
	quit(0 if not text.is_empty() else 1)


func _pcm(path: String) -> PackedFloat32Array:
	var bytes: PackedByteArray = FileAccess.get_file_as_bytes(path)
	var out := PackedFloat32Array()
	var i: int = 44
	while i + 1 < bytes.size():
		out.append(float(bytes.decode_s16(i)) / 32768.0)
		i += 2
	return out
