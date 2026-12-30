extends SceneTree
## Runs every test_*.gd beside it and quits with 1 unless all of them passed.
##
##   godot --headless --path <project> --script res://test/run_tests.gd -- --junit=<file>
##
## A script error ends the function it happens in and nothing else, so a broken test
## would look like one that passed. Errors are therefore counted, and a test that
## checked nothing fails.

const DIRECTORY := "res://test"
const JUNIT_OPTION := "--junit="


class ErrorCounter:
	extends Logger
	var script_errors := 0

	func _log_error(_function: String, _file: String, _line: int, _code: String, _rationale: String,
			_editor_notify: bool, error_type: int, _backtraces: Array[ScriptBacktrace]) -> void:
		if error_type == ERROR_TYPE_SCRIPT:
			script_errors += 1


var _errors := ErrorCounter.new()
var _cases := PackedStringArray()
var _failed := 0


func _initialize() -> void:
	OS.add_logger(_errors)
	# Only then is there a window to put something into.
	await process_frame
	for file in DirAccess.get_files_at(DIRECTORY):
		if file.begins_with("test_") and file.ends_with(".gd"):
			_run_file(file)
	if _cases.is_empty():
		_record("run_tests", "found_tests", "no test was found")
	_write_junit()
	print("TESTS %d run, %d failed" % [_cases.size(), _failed])
	quit(1 if _failed > 0 else 0)


func _run_file(file: String) -> void:
	var name := file.get_basename()
	var script: GDScript = load(DIRECTORY.path_join(file))
	if script == null or not script.can_instantiate():
		_record(name, "loads", "the file does not compile")
		return
	var count := 0
	for method in script.get_script_method_list():
		var test: String = method.name
		if not test.begins_with("test_"):
			continue
		count += 1
		var errors_before := _errors.script_errors
		var suite: Object = script.new()
		suite.call(test)
		var problems: PackedStringArray = suite.failures
		if suite.checks == 0:
			problems.append("it checked nothing")
		if _errors.script_errors > errors_before:
			problems.append("a script error stopped it, see the output")
		_record(name, test, "; ".join(problems))
	if count == 0:
		_record(name, "has_tests", "the file holds no test")


func _record(suite: String, test: String, problem: String) -> void:
	var case := '<testcase classname="hexapod_viewer.%s" name="%s"' % [suite, test]
	if problem.is_empty():
		_cases.append(case + "/>")
		print("ok      %s.%s" % [suite, test])
		return
	_failed += 1
	_cases.append('%s><failure message="%s"/></testcase>' % [case, problem.xml_escape(true)])
	print("FAILED  %s.%s: %s" % [suite, test, problem])


func _write_junit() -> void:
	for argument in OS.get_cmdline_user_args():
		if not argument.begins_with(JUNIT_OPTION):
			continue
		var file := FileAccess.open(argument.trim_prefix(JUNIT_OPTION), FileAccess.WRITE)
		if file == null:
			_failed += 1
			printerr("run_tests: cannot write %s" % argument)
			return
		file.store_string('<?xml version="1.0"?>\n<testsuite name="hexapod_viewer" tests="%d" failures="%d" errors="0">\n%s\n</testsuite>\n'
				% [_cases.size(), _failed, "\n".join(_cases)])
