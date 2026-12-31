extends "res://test/suite.gd"
## Over a link with gaps, a phone or a tunnel, no foot that stands slides: neither in the gap nor at its end nor
## after it. The gaps are cut into recordings of the real nodes: walk_recorded.jsonl and walk_pushed_recorded.jsonl
## have the ripple gait, walk_gaits_recorded.jsonl tripod and then wave, each with the body pushed for a part of it.

const CommandedPose := preload("res://commanded_pose.gd")
const Labels := preload("res://labels.gd")
const LinkWithGaps := preload("res://test/link_with_gaps.gd")
const RobotModel := preload("res://robot_model.gd")
const RobotMotion := preload("res://robot_motion.gd")
const RobotPanel := preload("res://robot_panel.gd")
const WalkPlace := preload("res://walk_place.gd")

const RIPPLE := "res://test/walk_recorded.jsonl"
const PUSHED := "res://test/walk_pushed_recorded.jsonl"
const GAITS := "res://test/walk_gaits_recorded.jsonl"
const MAYA := "res://test/maya_recorded.jsonl"
const GAPS_MS: Array[int] = [100, 250, 400, 550, 1000]
const FEEDS := {"both": ["gait", "joints"], "the walk": ["gait"], "the angles": ["joints"], "everything": ["gait", "joints", "motion", "pose_source"]}
## As test_robot_motion.gd allows without gaps.
const MOST_SLIDE_M := 0.004
## Of a foot in the air too, between two messages that came: it goes in a curve. The angles of another moment are
## up to 15 cm off.
const MOST_APART_M := 0.03
## No multiple of a cycle of any gait, so that each gap begins in another phase of the step.
const EVERY_MS := 1870
const FIRST_MS := 620
const NOW_MS := 5000
const GAIT_MS := 66


func _feeds(of: String) -> Array[String]:
	var topics: Array[String] = []
	topics.assign(FEEDS[of])
	return topics


## Every length of a gap in this recording and these topics.
func _check_gaps(file: String, of: String, is_late := false, source := "") -> void:
	var messages := LinkWithGaps.recorded(file)
	if not source.is_empty():
		messages = messages.map(func(m: Dictionary) -> Dictionary: return m.merged({"data": {"text": source}}, true) if m["topic"] == "pose_source" else m)
	var holds := LinkWithGaps.footholds(messages)
	var whole := LinkWithGaps.watch(messages, holds)
	var slid := PackedStringArray()
	for i in GAPS_MS.size():
		var gap_ms := GAPS_MS[i]
		var seen := LinkWithGaps.watch(LinkWithGaps.cut(messages, _feeds(of), gap_ms, FIRST_MS + 97 * i, EVERY_MS, is_late), holds)
		var what := "%s, %d ms of %s %s" % [file.get_file(), gap_ms, of, "late" if is_late else "lost"]
		check(seen["slid"] < MOST_SLIDE_M, "%s: a foot slid %.1f mm" % [what, seen["slid"] * 1000])
		check(seen["off"] < MOST_SLIDE_M, "%s: a foot stood %.1f mm from every place where it ever stood" % [what, seen["off"] * 1000])
		check(seen["apart"] < MOST_APART_M, "%s: the angles were %.0f mm off their place" % [what, seen["apart"] * 1000])
		check(seen["stands"] > 15 and absf(seen["end"].distance_to(whole["end"])) < 0.02, "%s: it walked all the way, %d stands" % [what, seen["stands"]])
		slid.append("%.1f" % (maxf(seen["slid"], seen["off"]) * 1000))
	print("test_gaps: %s, gaps of %s ms, %s %s: a foot slid %s mm" % [file.get_file(), GAPS_MS, of, "late" if is_late else "lost", ", ".join(slid)])


func test_no_foot_slides_when_both_feeds_are_lost() -> void:
	for file: String in [RIPPLE, PUSHED, GAITS]:
		_check_gaps(file, "both")


func test_no_foot_slides_when_the_walk_is_lost() -> void:
	for file: String in [RIPPLE, PUSHED, GAITS]:
		_check_gaps(file, "the walk")


func test_no_foot_slides_when_the_angles_are_lost() -> void:
	for file: String in [RIPPLE, PUSHED, GAITS]:
		_check_gaps(file, "the angles")


## The bridge is not heard either, so at the end of the gap nobody has said whose angles these are.
func test_no_foot_slides_when_everything_is_lost() -> void:
	_check_gaps(GAITS, "everything")


func test_no_foot_slides_after_messages_that_come_in_a_burst() -> void:
	for file: String in [RIPPLE, PUSHED, GAITS]:
		for of: String in ["both", "the walk", "the angles"]:
			_check_gaps(file, of, true)


## Her rig follows the steps of the walk, and the body is worked out.
func test_no_foot_slides_while_maya_follows_a_walk() -> void:
	for of: String in ["both", "the walk", "the angles"]:
		_check_gaps(RIPPLE, of, false, "maya")


## The body moves over feet that stay, in the recorded poses of the rig. The log has the walk only when it changed.
func test_no_foot_slides_when_maya_moves_the_body() -> void:
	for span: Array in [[70, 17000], [70764, 88000]]:
		var messages := []
		var gait: Dictionary = LinkWithGaps.recorded(MAYA)[2]["data"]
		for message: Dictionary in LinkWithGaps.recorded(MAYA):
			if message["topic"] == "joints" and message["at_ms"] >= span[0] and message["at_ms"] < span[1]:
				messages.append(message.merged({"at_ms": message["at_ms"] - span[0]}, true))
		check(messages.size() > 10, "poses")
		for at_ms in range(0, span[1] - span[0], GAIT_MS):
			messages.append({"at_ms": at_ms, "topic": "motion", "data": {"enabled": true}})
			messages.append({"at_ms": at_ms, "topic": "pose_source", "data": {"text": "maya"}})
			messages.append({"at_ms": at_ms, "topic": "gait", "data": gait})
		messages.sort_custom(func(a: Dictionary, b: Dictionary) -> bool: return a["at_ms"] < b["at_ms"])
		var holds := LinkWithGaps.footholds(messages)
		for of: String in ["both", "the walk", "the angles"]:
			for gap_ms: int in [400, 1000]:
				var seen := LinkWithGaps.watch(LinkWithGaps.cut(messages, _feeds(of), gap_ms, FIRST_MS, EVERY_MS), holds)
				check(seen["slid"] < MOST_SLIDE_M and seen["off"] < MOST_SLIDE_M,
						"%s, %d ms of %s: slid %.1f mm, %.1f mm off" % [span, gap_ms, of, seen["slid"] * 1000, seen["off"] * 1000])
				check(seen["said"].has(Labels.PLACE_WORKED_OUT % 6), "a body was worked out: %s" % [seen["said"].keys()])


## What was cut is what the test says it is.
func test_the_gaps_are_cut_where_they_should_be() -> void:
	var messages := []
	for i in 10:
		for topic: String in ["gait", "joints"]:
			messages.append({"at_ms": 100 * i, "topic": topic, "data": {"i": i}})
	var told := func(left: Array, topic: String) -> Array:
		return left.filter(func(m: Dictionary) -> bool: return m["topic"] == topic).map(func(m: Dictionary) -> Array: return [m["at_ms"], m["data"]["i"]])
	var left := LinkWithGaps.cut(messages, _feeds("the walk"), 250, 150, 500)
	check_equal(told.call(left, "gait").map(func(m: Array) -> int: return m[1]), [0, 1, 4, 5, 6, 9], "200, 300, 700 and 800 are lost")
	check_equal(told.call(left, "joints").size(), 10, "of one feed alone")
	left = LinkWithGaps.cut(messages, _feeds("both"), 250, 150, 500, true)
	check_equal(told.call(left, "gait").map(func(m: Array) -> int: return m[0]), [0, 100, 400, 400, 400, 500, 600, 900, 900, 900], "late, at the end of the gap")
	check_equal(told.call(left, "joints").map(func(m: Array) -> int: return m[1]), range(10), "in their order")
	var at := left.map(func(m: Dictionary) -> int: return m["at_ms"])
	var sorted := at.duplicate()
	sorted.sort()
	check_equal(at, sorted, "and none comes before its time")


## Told picture by picture until `end_ms`, one every `picture_ms`: {at_ms, words over the model, line, place of the
## robot, of the camera, angles}.
func _pictures(messages: Array, end_ms: int, picture_ms := 20) -> Array[Dictionary]:
	var panel := RobotPanel.new()
	var pictures: Array[Dictionary] = []
	var next := 0
	for now_ms in range(picture_ms, end_ms, picture_ms):
		while next < messages.size() and messages[next]["at_ms"] <= now_ms:
			LinkWithGaps.give(panel, messages[next]["topic"], messages[next]["data"], now_ms)
			next += 1
		if now_ms % 100 < picture_ms:
			panel.take_status({"joint_command_age_s": 0.0}, now_ms)
			panel.refresh(now_ms)
		panel.move(now_ms, picture_ms / 1000.0)
		pictures.append({"at_ms": now_ms, "model": panel.shown()["model"], "line": panel.shown()["place"]["said"],
				"robot": panel._view._place, "camera": panel._view._orbit.centre, "degrees": panel._view._shown_degrees})
	panel.free()
	return pictures


func _one_gap(of: String, gap_ms: int) -> Array[Dictionary]:
	return _pictures(LinkWithGaps.cut(LinkWithGaps.recorded(RIPPLE), _feeds(of), gap_ms, 4000, 1 << 30), 4000 + gap_ms + 800)


## The line and the words over the model come together, 0.3 s after the first message that is missing was due.
func test_what_the_panel_shows_and_says_in_a_gap() -> void:
	for of: String in ["both", "the walk", "the angles"]:
		for gap_ms: int in [1000, 2000]:
			var pictures := _one_gap(of, gap_ms)
			var end_ms := 4000 + gap_ms
			var what := "%s, %d ms" % [of, gap_ms]
			var at := func(ms: int) -> Dictionary: return pictures[ms / 20 - 1]
			for ms: int in [3900, 4200]:
				check_equal([at.call(ms)["model"], at.call(ms)["line"]], ["", Labels.PLACE_COUNTED], "%s, at %d: no silence yet" % [what, ms])
			# From 4400 on: the first walk after the last angles may still move that pair by a millimetre, drawn 150 ms later.
			for ms: int in [4500, 4800, end_ms - 200, end_ms - 20]:
				check_equal([at.call(ms)["model"], at.call(ms)["line"]], [Labels.NOT_LIVE, Labels.NO_DATA], "%s, at %d: it says so" % [what, ms])
				check_equal([at.call(ms)["robot"], at.call(ms)["degrees"]], [at.call(4400)["robot"], at.call(4400)["degrees"]], "%s, at %d: the robot stays as a whole" % [what, ms])
			check_equal([at.call(end_ms + 600)["model"], at.call(end_ms + 600)["line"]], ["", Labels.PLACE_COUNTED], "%s: and it is over" % what)
			var leaps := 0
			for i in range((end_ms - 100) / 20, (end_ms + 400) / 20):
				var way: float = pictures[i]["robot"].distance_to(pictures[i - 1]["robot"])
				leaps += int(way > 0.03)
				check(way < 0.005 or way > 0.03, "%s, at %d: it neither glides nor runs, %.1f mm" % [what, pictures[i]["at_ms"], way * 1000])
			check_equal(leaps, 1, "%s: one leap to the newest moment" % what)


## When NOT LIVE came over the model and when it went, [from, to] for each time.
func _times_of_the_words(pictures: Array[Dictionary]) -> Array:
	var times := []
	var said := ""
	for picture in pictures:
		# Before the first pose there is none to say it of.
		var words: String = picture["model"] if picture["at_ms"] > 300 else ""
		if words != said and words == Labels.NOT_LIVE:
			times.append([picture["at_ms"], -1])
		elif words != said and said == Labels.NOT_LIVE:
			times[-1][1] = picture["at_ms"]
		said = words
	return times


## Owner, 31 December 2026: a link that loses messages has to be seen over the robot. For 0.3 s it is only late.
func test_a_short_gap_brings_no_words_over_the_model() -> void:
	for file: String in [RIPPLE, PUSHED, GAITS]:
		for of: String in ["both", "the walk", "the angles"]:
			for from_ms: int in [2500, 3333, 4020, 5110]:
				var pictures := _pictures(LinkWithGaps.cut(LinkWithGaps.recorded(file), _feeds(of), 250, from_ms, 1 << 30), from_ms + 1000, 16)
				check_equal(_times_of_the_words(pictures), [], "%s, 250 ms of %s from %d" % [file.get_file(), of, from_ms])


func test_a_longer_gap_brings_words_that_can_be_read() -> void:
	for file: String in [RIPPLE, PUSHED, GAITS]:
		for of: String in ["both", "the walk", "the angles", "everything"]:
			for gap_ms: int in [400, 550]:
				var pictures := _pictures(LinkWithGaps.cut(LinkWithGaps.recorded(file), _feeds(of), gap_ms, 4000, 1 << 30), 6000, 16)
				var times := _times_of_the_words(pictures)
				var what := "%s, %d ms of %s: %s" % [file.get_file(), gap_ms, of, times]
				check_equal(times.size(), 1, what)
				for time: Array in times:
					# The last message came up to 110 ms before the gap, and a picture up to 16 ms after its time.
					check(time[0] >= 4000 + RobotMotion.LOST_MS - 110 and time[0] <= 4000 + RobotMotion.LOST_MS + 16, "in time: " + what)
					check(time[1] - time[0] >= 1000 and time[1] - time[0] <= 1016, "for a second and no longer: " + what)
					var lines := pictures.filter(func(picture: Dictionary) -> bool: return picture["at_ms"] in [time[0], time[1]]).map(func(picture: Dictionary) -> String: return picture["line"])
					check_equal(lines, [Labels.NO_DATA, Labels.PLACE_COUNTED], "the line says it in the same picture, and what is true at the end: " + what)


## One gap after another: each word is there for a second, and none for one picture.
func test_the_words_do_not_blink_on_a_link_with_many_gaps() -> void:
	for gap_ms: int in [250, 330, 400, 550]:
		for every_ms: int in [700, 1370]:
			var pictures := _pictures(LinkWithGaps.cut(LinkWithGaps.recorded(PUSHED), _feeds("both"), gap_ms, FIRST_MS, every_ms), 8000, 16)
			for time: Array in _times_of_the_words(pictures):
				check(time[1] < 0 or time[1] - time[0] >= 1000, "%d ms every %d: from %d to %d" % [gap_ms, every_ms, time[0], time[1]])


## The whole link is gone: the walk is given up after 5 s and the pose after its own 5 s, and the words stay all the time.
func test_a_link_that_is_gone_keeps_the_words() -> void:
	var messages := LinkWithGaps.recorded(RIPPLE).filter(func(m: Dictionary) -> bool: return m["at_ms"] < 4000)
	var panel := RobotPanel.new()
	var next := 0
	var pictures: Array[Dictionary] = []
	for now_ms in range(20, 14000, 20):
		while next < messages.size() and messages[next]["at_ms"] <= now_ms:
			LinkWithGaps.give(panel, messages[next]["topic"], messages[next]["data"], now_ms)
			next += 1
		# The last message is one of these, so that the walk is given up before the pose is.
		if now_ms % 100 == 0 and now_ms < 4500:
			panel.take_status({"joint_command_age_s": 0.0}, now_ms)
		if now_ms % 100 == 0:
			panel.refresh(now_ms)
		panel.move(now_ms, 0.02)
		pictures.append({"at_ms": now_ms, "model": panel.shown()["model"]})
	panel.free()
	var times := _times_of_the_words(pictures)
	check(times.size() == 1 and times[0][1] == -1 and times[0][0] < 4400, "once and for good: %s" % [times])


## Nothing is missing, but the angles belong to no moment of the walk: the robot that is drawn is old all the same. Not
## at once, because the next ones mostly do.
func test_angles_that_fit_nowhere_bring_the_words_too() -> void:
	var messages := LinkWithGaps.recorded(RIPPLE).map(func(m: Dictionary) -> Dictionary:
		if m["topic"] != "joints" or m["at_ms"] < 4000:
			return m
		var data: Dictionary = m["data"].duplicate(true)
		data["position"][0] += 20.0
		return m.merged({"data": data}, true))
	var times := _times_of_the_words(_pictures(messages, 6000))
	check(times.size() == 1 and times[0][0] >= 4000 + 450 and times[0][0] <= 4000 + 620 and times[0][1] == -1, "%s" % [times])


## A robot whose walk was never heard has angles, and they come for ever while there is a link.
func test_without_a_walk_the_angles_alone_tell_of_the_link() -> void:
	var messages := LinkWithGaps.recorded(RIPPLE).filter(func(m: Dictionary) -> bool: return m["topic"] == "joints")
	var times := _times_of_the_words(_pictures(LinkWithGaps.cut(messages, _feeds("the angles"), 550, 4000, 1 << 30), 6000))
	check(times.size() == 1 and times[0][1] - times[0][0] == 1000, "%s" % [times])


## It eases after a robot that went on in the gap, and goes along at once only when that was a long way.
func test_the_camera_eases_after_a_gap() -> void:
	var has_eased := false
	var has_leapt := false
	for of: String in ["both", "the walk", "the angles"]:
		for gap_ms: int in [550, 1000, 2600]:
			var pictures := _one_gap(of, gap_ms)
			for i in range(4000 / 20, pictures.size()):
				var way: float = pictures[i]["robot"].distance_to(pictures[i - 1]["robot"])
				var left: float = pictures[i]["robot"].distance_to(pictures[i - 1]["camera"])
				var went: float = pictures[i]["camera"].distance_to(pictures[i - 1]["camera"])
				var what := "%d ms of %s, at %d: the camera went %.1f of %.1f mm" % [gap_ms, of, pictures[i]["at_ms"], went * 1000, left * 1000]
				if way > 0.25:
					has_leapt = true
					check(pictures[i]["camera"] == pictures[i]["robot"], what)
				else:
					has_eased = has_eased or way > 0.12
					check(went < 0.1 * left + 0.0003, what)
	check(has_eased and has_leapt, "both were tried: %s, %s" % [has_eased, has_leapt])


## A walk that was started again near where it was is no way that the robot went, but one that is as far on after a
## gap can be.
func test_the_camera_goes_along_at_once_when_the_count_starts_again() -> void:
	var first: Dictionary = LinkWithGaps.recorded(RIPPLE).filter(func(m: Dictionary) -> bool: return m["topic"] == "gait")[0]["data"]
	for then: Array in [[66, 1], [700, 0]]:
		var motion := RobotMotion.new()
		motion.take_gait(first.merged({"base_x": 0.15}, true), NOW_MS)
		motion.step({}, NOW_MS)
		motion.take_gait(first.merged({"base_x": 0.0}, true), NOW_MS + then[0])
		motion.step({}, NOW_MS + then[0])
		check_equal(motion.frame(NOW_MS + 2000)["place"]["base"], Vector2.ZERO, "it is there")
		check_equal(motion.frame(NOW_MS + 2000)["jumps"], then[1], "after %d ms" % then[0])
		check_equal(motion.frame(NOW_MS + then[0] + RobotMotion.DELAY_MS - 1)["place"]["base"], Vector2(0.15, 0.0), "and not on the way, after %d ms" % then[0])


## Whoever stops the robot on a bad link wants to see that it stopped. The joypad still walks, and the bridge says "walk".
func test_a_robot_stopped_in_a_gap_is_shown_when_the_gap_ends() -> void:
	const STOP_MS := 4300
	const END_MS := 4600
	var messages := []
	var last := {}
	for message: Dictionary in LinkWithGaps.recorded(RIPPLE):
		var data: Dictionary = message["data"]
		if message["topic"] == "joints":
			last = data if message["at_ms"] < STOP_MS or last.is_empty() else last
			data = last
		elif message["topic"] == "motion" and message["at_ms"] >= STOP_MS:
			data = {"enabled": false}
		messages.append(message.merged({"data": data}, true))
	var stopped := CommandedPose.pose_of(last["name"], last["position"])
	var pictures := _pictures(LinkWithGaps.cut(messages, _feeds("everything"), END_MS - 4000, 4000, 1 << 30), 8000)
	var held: Vector3 = pictures[4500 / 20 - 1]["robot"]
	var times := _times_of_the_words(pictures)
	check(times.size() == 1 and times[0][1] - times[0][0] == 1000, "the link did lose messages: %s" % [times])
	for picture in pictures.slice((END_MS + 400) / 20):
		check_equal(picture["line"], Labels.PLACE_APART, "at %d" % picture["at_ms"])
		check_equal(picture["degrees"], stopped, "at %d: the legs as they were stopped" % picture["at_ms"])
		check_equal(picture["robot"], held, "at %d: on the last place that is known" % picture["at_ms"])


func test_a_whole_recording_is_never_said_to_be_silent() -> void:
	for file: String in [RIPPLE, PUSHED, GAITS]:
		var messages := LinkWithGaps.recorded(file)
		var seen := LinkWithGaps.watch(messages, LinkWithGaps.footholds(messages))
		check_equal(seen["said"].keys(), [Labels.PLACE_COUNTED], file.get_file())
		check(seen["still_ms"] < 2500 and seen["slid"] < 0.003, "%s: it goes as before: %s" % [file.get_file(), seen])


## Every message is further from the one before than the walk is waited for: the robot goes from one moment that
## fits to the next, or stays.
func test_a_link_that_is_nothing_but_gaps_slides_no_foot() -> void:
	var messages := LinkWithGaps.recorded(GAITS)
	var holds := LinkWithGaps.footholds(messages)
	for of: String in ["both", "the walk"]:
		var seen := LinkWithGaps.watch(LinkWithGaps.cut(messages, _feeds(of), 350, 300, 420), holds)
		check(seen["slid"] < MOST_SLIDE_M and seen["off"] < MOST_SLIDE_M, "%s: slid %.1f mm, %.1f mm off" % [of, seen["slid"] * 1000, seen["off"] * 1000])


## A walk that fell silent for good says nothing of the legs any more, and they are drawn without it.
func test_after_a_long_silence_the_legs_go_on_without_the_walk() -> void:
	var motion := RobotMotion.new()
	var gait: Dictionary = LinkWithGaps.recorded(MAYA)[2]["data"]
	var rest := {}
	for joint in RobotModel.joints():
		rest[joint] = 90.0
	motion.take_motion({"enabled": true}, NOW_MS)
	motion.take_source({"text": "walk"}, NOW_MS)
	motion.take_gait(gait, NOW_MS)
	motion.step(rest, NOW_MS)
	var other := rest.merged({"L_mid_coxa_jnt": 95.0}, true)
	var given_up_ms := NOW_MS + RobotMotion.GIVEN_UP_MS
	for now_ms: int in [NOW_MS + 400, NOW_MS + 1000, given_up_ms - 1]:
		motion.step(other, now_ms)
		check_equal(motion.frame(now_ms + 200)["degrees"], rest, "at %d they stay" % now_ms)
		check(motion.is_waiting(now_ms), "at %d that is said" % now_ms)
	motion.step(other, given_up_ms)
	check_equal(motion.frame(given_up_ms + 100)["degrees"], rest, "not gradually")
	check_equal(motion.frame(given_up_ms + 200)["degrees"], other, "they go on")
	check(not motion.is_waiting(given_up_ms), "and nothing is waited for")


## The same for angles that are said to be the walk's and are not, as from another version of the robot.
func test_angles_that_never_fit_are_drawn_in_the_end() -> void:
	var motion := RobotMotion.new()
	var gait: Dictionary = LinkWithGaps.recorded(MAYA)[2]["data"]
	var shown := {}
	for i in 100:
		var now_ms := NOW_MS + GAIT_MS * i
		var degrees := {}
		for joint in RobotModel.joints():
			degrees[joint] = 60.0 + 0.1 * i
		motion.take_motion({"enabled": true}, now_ms)
		motion.take_source({"text": "walk"}, now_ms)
		motion.take_gait(gait, now_ms)
		motion.step(degrees, now_ms)
		shown[i] = motion._frames.back()["degrees"]["L_mid_coxa_jnt"]
	check_equal(shown[70], 60.0, "for a while they are waited for")
	check(is_equal_approx(shown[80], 68.0) and is_equal_approx(shown[99], 69.9), "then they are drawn: %s, %s" % [shown[80], shown[99]])


## The walk starts in the gap, under legs of Maya that do not move.
func test_a_walk_that_starts_in_a_gap_does_not_take_a_still_robot_along() -> void:
	var gait: Dictionary = LinkWithGaps.recorded(MAYA)[2]["data"]
	var degrees := CommandedPose.pose_of(LinkWithGaps.recorded(MAYA)[4]["data"]["name"], LinkWithGaps.recorded(MAYA)[4]["data"]["position"])
	for gap_ms: int in [250, 550, 1000]:
		var motion := RobotMotion.new()
		var first := {}
		for i in 30:
			var now_ms := NOW_MS + GAIT_MS * i + (gap_ms if i >= 10 else 0)
			var walked := 0.0 if i < 10 else 0.003 * (i - 9) + 0.0001 * gap_ms
			motion.take_motion({"enabled": true}, now_ms)
			motion.take_source({"text": "maya"}, now_ms)
			motion.take_gait(gait.merged({"walking": i >= 10, "base_x": gait["base_x"] + walked}, true), now_ms)
			motion.step(degrees, now_ms)
			var place: Dictionary = motion._frames.back()["place"]
			first = place if i == 0 else first
			check(place["base"] == first["base"] and WalkPlace.body(place).is_equal_approx(WalkPlace.body(first)), "%d ms, step %d: it stays" % [gap_ms, i])
		check(first.has(WalkPlace.WORKED_OUT) and motion.is_held(), "%d ms: and that is said" % gap_ms)


## Angles from between two messages of the walk have their place there, unless the two are so far apart that
## nobody knows what was between.
func test_nothing_is_made_up_inside_a_gap() -> void:
	var walks: Array[Dictionary] = []
	var angles := {}
	var between := 0
	for message: Dictionary in LinkWithGaps.recorded(RIPPLE):
		if message["topic"] == "joints":
			angles = CommandedPose.pose_of(message["data"]["name"], message["data"]["position"])
		if message["topic"] != "gait" or not message["data"]["walking"]:
			continue
		walks.append(message["data"])
		if walks.size() < 3:
			continue
		var bases := {}
		for apart_ms: int in [RobotMotion.SILENCE_MS, RobotMotion.SILENCE_MS + 1]:
			var motion := RobotMotion.new()
			for i in 2:
				var now_ms := NOW_MS + apart_ms * i
				motion.take_motion({"enabled": true}, now_ms)
				motion.take_source({"text": "walk"}, now_ms)
				motion.take_gait(walks[i - 2], now_ms)
				motion.step(angles if i == 1 else angles.merged({"L_mid_coxa_jnt": 90.0}, true), now_ms)
			bases[apart_ms] = motion._frames.back()["place"]["base"] if motion._frames.size() == 2 else null
		var ends := walks.slice(-2).map(func(data: Dictionary) -> Vector2: return Vector2(data["base_x"], data["base_y"]))
		var near: Variant = bases[RobotMotion.SILENCE_MS]
		if near != null and near != ends[0] and near != ends[1]:
			between += 1
			var far: Variant = bases[RobotMotion.SILENCE_MS + 1]
			check(far == null or far == ends[0] or far == ends[1], "at %s, between %s" % [far, ends])
	check(between > 30, "%d angles from between two messages" % between)


## The same for what is drawn from one pair to the next, also where no foot would slide on the way.
func test_nothing_is_drawn_between_moments_far_apart() -> void:
	var gait: Dictionary = LinkWithGaps.recorded(MAYA)[2]["data"]
	var joints: Dictionary = LinkWithGaps.recorded(MAYA)[4]["data"]
	var first := CommandedPose.pose_of(joints["name"], joints["position"])
	var second := first.merged({"L_mid_coxa_jnt": first["L_mid_coxa_jnt"] + 0.1}, true)
	for apart_ms: int in [RobotMotion.SILENCE_MS, RobotMotion.SILENCE_MS + 1]:
		var motion := RobotMotion.new()
		for i in 2:
			var now_ms := NOW_MS + apart_ms * i
			motion.take_motion({"enabled": true}, now_ms)
			motion.take_source({"text": "maya"}, now_ms)
			motion.take_gait(gait, now_ms)
			motion.step([first, second][i], now_ms)
		var middle: Dictionary = motion.frame(NOW_MS + 150 + RobotMotion.DELAY_MS)["degrees"]
		check_equal(middle == first, apart_ms > RobotMotion.SILENCE_MS, "%d ms apart: %s" % [apart_ms, middle["L_mid_coxa_jnt"]])
		check_equal(motion.frame(NOW_MS + apart_ms + RobotMotion.DELAY_MS)["degrees"], second, "and then it is there")


## The walk comes late and all at once, and the angles are a little newer than the last of it. A cycle ago the
## legs were the same, but not the place.
func test_after_a_burst_the_robot_is_not_a_cycle_behind() -> void:
	var walks: Array[Dictionary] = []
	var burst := 14
	var heard := 0
	var placed := 0
	for message: Dictionary in LinkWithGaps.recorded(GAITS):
		if message["topic"] == "gait" and message["data"]["walking"] and message["data"]["gait"] == "tripod":
			walks.append(message["data"])
		if message["topic"] != "joints" or walks.size() <= burst or walks[-1]["base_x"] > 0.6:
			continue
		# A panel takes long to make: some will do.
		heard += 1
		if heard % 4 != 0:
			continue
		for ahead: int in [0, 1, 2]:
			var panel := RobotPanel.new()
			panel.take_motion({"enabled": true}, NOW_MS)
			panel.take_source({"text": "walk"}, NOW_MS)
			panel.take_status({"joint_command_age_s": 0.0}, NOW_MS)
			panel.take_joints(message["data"], NOW_MS)
			for data: Dictionary in walks.slice(-burst - ahead, walks.size() - ahead):
				panel.take_gait(data, NOW_MS)
			panel.move(NOW_MS, 0.0)
			var pair: Dictionary = panel._motion._frames.back()
			panel.free()
			placed += int(pair["fits"])
			var behind: float = walks[-1]["base_x"] - pair["place"]["base"].x
			check(not pair["fits"] or behind < 0.1, "%d messages short, %.0f mm behind" % [ahead, behind * 1000])
	check(placed > 3, "%d placed" % placed)


## A robot that stands fits every moment of the last ones, one of them best by the rounding: it is said to be of now.
func test_of_the_moments_that_fit_the_newest_is_taken() -> void:
	var motion := RobotMotion.new()
	var joints: Dictionary = LinkWithGaps.recorded(MAYA)[4]["data"]
	var degrees := CommandedPose.pose_of(joints["name"], joints["position"])
	var gait: Dictionary = LinkWithGaps.recorded(MAYA)[2]["data"]
	var exact := gait.duplicate()
	for axis: String in ["foot_x", "foot_y"]:
		exact[axis] = []
	for leg: String in ["L_front", "L_mid", "L_back", "R_front", "R_mid", "R_back"]:
		var foot := WalkPlace.body(WalkPlace.of(gait)) * RobotModel.foot_of(leg, degrees)
		exact["foot_x"].append(foot.x)
		exact["foot_y"].append(-foot.z)
	motion.take_motion({"enabled": true}, NOW_MS)
	motion.take_source({"text": "walk"}, NOW_MS)
	for i in 4:
		motion.take_gait(exact.merged({"foot_x": exact["foot_x"].map(func(x: float) -> float: return x + [0.0, 0.0015, 0.001, 0.001][i])}, true), NOW_MS + GAIT_MS * i)
	motion.step(degrees, NOW_MS + 3 * GAIT_MS)
	var pair: Dictionary = motion._frames.back()
	check_equal([pair["fits"], pair["of_ms"]], [true, NOW_MS + 3 * GAIT_MS], "the moment")


## A window opened while the robot walks has angles before it knows their moment. When it does, the robot is there
## at once, and its feet do not slide from the one to the other.
func test_from_a_first_pair_that_does_not_fit_it_leaps() -> void:
	var messages := LinkWithGaps.recorded(GAITS)
	var angles := {}
	var leaps := 0
	var motion: RobotMotion = null
	for message: Dictionary in messages:
		var now_ms := int(message["at_ms"])
		if message["topic"] == "joints":
			angles = CommandedPose.pose_of(message["data"]["name"], message["data"]["position"])
		if message["topic"] != "gait" or not message["data"]["walking"]:
			continue
		if motion == null or motion._frames.size() > 1:
			motion = RobotMotion.new()
		motion.take_motion({"enabled": true}, now_ms)
		motion.take_source({"text": "walk"}, now_ms)
		motion.take_gait(message["data"], now_ms)
		motion.step(angles, now_ms)
		if motion._frames.size() == 2 and not motion._frames[0]["fits"] and motion._frames[1]["fits"]:
			leaps += 1
			var before := motion.frame(motion._frames[1]["at_ms"] + RobotMotion.DELAY_MS - 1)
			check_equal(before["degrees"], motion._frames[0]["degrees"], "not on the way, at %d" % now_ms)
	check(leaps > 20, "%d windows" % leaps)


## On a link without gaps it goes evenly from each pair to the next: a leap would be a jerk nobody needs.
func test_without_gaps_the_robot_never_leaps() -> void:
	for file: String in [RIPPLE, PUSHED, GAITS]:
		var panel := RobotPanel.new()
		var steps := 0
		var leaps := PackedInt32Array()
		var waits := 0
		for message: Dictionary in LinkWithGaps.recorded(file):
			var now_ms := int(message["at_ms"])
			panel.take_status({"joint_command_age_s": 0.0}, now_ms)
			LinkWithGaps.give(panel, message["topic"], message["data"], now_ms)
			if message["topic"] != "gait" or not message["data"]["walking"]:
				continue
			panel.move(now_ms, 0.0)
			steps += 1
			var pair: Dictionary = panel._motion._frames.back()
			if pair["at_ms"] != now_ms:
				waits += 1
			elif pair["leaps"]:
				leaps.append(now_ms)
		panel.free()
		check(steps > 100 and leaps.is_empty(), "%s: %d steps, leaps at %s" % [file.get_file(), steps, leaps])
		check(waits < 0.05 * steps, "%s: %d of %d steps had no place" % [file.get_file(), waits, steps])


## Maya fell silent with a pose that no moment explains. Legs that nobody hears from are not legs that stand still
## while the walk goes on, so they are not put on its newest place, however long it takes.
func test_a_last_pose_of_maya_that_fits_nowhere_is_not_carried_along() -> void:
	const LAST_MS := 4000
	var panel := RobotPanel.new()
	var angles := {}
	var stayed := {}
	for message: Dictionary in LinkWithGaps.recorded(RIPPLE):
		var now_ms := int(message["at_ms"])
		var data: Dictionary = {"text": "maya"} if message["topic"] == "pose_source" else message["data"]
		if message["topic"] == "joints" and now_ms > LAST_MS:
			if not angles.is_empty():
				continue
			angles = data.duplicate(true)
			angles["position"][0] += 20.0
			data = angles
			stayed = panel._motion._frames.back()
		LinkWithGaps.give(panel, message["topic"], data, now_ms)
		panel.take_status({"joint_command_age_s": 0.0}, now_ms)
		panel.move(now_ms, 0.0)
		if not stayed.is_empty() and message["data"].get("walking", false):
			check_equal(panel._motion._frames.back(), stayed, "at %d" % now_ms)
			check(now_ms < LAST_MS + 500 or panel._motion.is_waiting(now_ms), "at %d it says so" % now_ms)
	check(not stayed.is_empty(), "a last pose")
	panel.free()


func test_a_foot_that_stays_in_the_air_has_no_way_on_the_ground() -> void:
	check_equal(RobotMotion._share_on_ground(0.01, 0.01), 0.0, "level")
	check_equal(RobotMotion._share_on_ground(0.01, 0.02), 0.0, "rising")
	check_equal(RobotMotion._share_on_ground(0.0, 0.0), 1.0, "standing")
	check(is_equal_approx(RobotMotion._share_on_ground(0.0, 0.01), RobotMotion.GROUND_M / 0.01), "lifting")
	check(is_equal_approx(RobotMotion._share_on_ground(0.01, 0.0), RobotMotion.GROUND_M / 0.01), "landing")


## The moment of a new pair is already up to 150 ms old. That is no silence, or a gap of 150 ms would be one.
func test_the_silence_is_counted_from_the_messages_and_not_from_their_moment() -> void:
	var panel := RobotPanel.new()
	var tried := 0
	for message: Dictionary in LinkWithGaps.recorded(GAITS):
		var now_ms := int(message["at_ms"])
		LinkWithGaps.give(panel, message["topic"], message["data"], now_ms)
		panel.take_status({"joint_command_age_s": 0.0}, now_ms)
		panel.move(now_ms, 0.0)
		var pair: Dictionary = {} if panel._motion._frames.is_empty() else panel._motion._frames.back()
		if pair.is_empty() or pair["at_ms"] != now_ms or now_ms - pair["of_ms"] < 60:
			continue
		tried += 1
		var heard_ms: int = mini(now_ms, panel._motion._angles_ms)
		check(not panel._motion.is_waiting(heard_ms + RobotMotion.LOST_MS - 1), "at %d, of %d: not yet" % [now_ms, pair["of_ms"]])
		check(panel._motion.is_waiting(heard_ms + RobotMotion.LOST_MS), "at %d: now" % now_ms)
	check(tried > 5, "%d pairs" % tried)
	panel.free()
