extends "res://test/suite.gd"
## Which of the two the one button is, and what a press of it sends.

const ArmOrStop := preload("res://arm_or_stop.gd")

const START_MS := 10000
const SETTLED_MS := START_MS + ArmOrStop.SETTLED_MS
const TICKET := "7"


func test_it_is_stop_until_the_robot_was_stopped_for_a_while() -> void:
	var button := ArmOrStop.new()
	check_equal(button.shown, ArmOrStop.STOP, "before anybody said anything")
	button.see(false, START_MS - 1)
	button.see(true, START_MS)
	check_equal(button.shown, ArmOrStop.STOP, "stopped just now: a finger may be on its way down")
	button.see(true, SETTLED_MS - 1)
	check_equal(button.shown, ArmOrStop.STOP, "not yet")
	button.see(true, SETTLED_MS)
	check_equal(button.shown, ArmOrStop.ARM, "it stayed stopped")


func test_it_turns_to_stop_at_once_and_waits_again() -> void:
	var button := _showing_arm()
	button.see(false, SETTLED_MS + 1)
	check_equal(button.shown, ArmOrStop.STOP, "at once")
	button.see(true, SETTLED_MS + 2)
	button.see(true, SETTLED_MS + 1 + ArmOrStop.SETTLED_MS)
	check_equal(button.shown, ArmOrStop.STOP, "counted anew")
	button.see(true, SETTLED_MS + 2 + ArmOrStop.SETTLED_MS)
	check_equal(button.shown, ArmOrStop.ARM, "and arm again")


func test_a_press_on_stop_never_becomes_an_arm() -> void:
	var button := ArmOrStop.new()
	button.see(true, START_MS)
	check_equal(button.press(TICKET), ArmOrStop.STOP, "it said stop")
	button.see(true, SETTLED_MS)
	check_equal(button.shown, ArmOrStop.ARM, "the word changed under the finger")
	check_equal(button.let_go(), ArmOrStop.Outcome.NOTHING, "the stop went out at the press, and nothing follows")


func test_a_press_on_arm_arms_with_the_ticket_of_the_press() -> void:
	var button := _showing_arm()
	check_equal(button.press(TICKET), ArmOrStop.ARM, "it said arm")
	check_equal([button.let_go(), button.ticket], [ArmOrStop.Outcome.ARM, TICKET], "when the finger lifts")
	check_equal(button.let_go(), ArmOrStop.Outcome.NOTHING, "once")


# The state is unknown for a moment: the bridge refuses the arm by its ticket if it must.
func test_a_word_that_changed_under_the_finger_does_not_change_the_press() -> void:
	var button := _showing_arm()
	button.press(TICKET)
	button.see(false, SETTLED_MS + 1)
	check_equal([button.shown, button.let_go()], [ArmOrStop.STOP, ArmOrStop.Outcome.ARM], "what was shown at the press")


func test_a_robot_that_was_armed_or_stopped_under_the_finger_is_not_armed() -> void:
	var button := _showing_arm()
	button.press(TICKET)
	button.overtake()
	button.see(true, SETTLED_MS + 1)
	check_equal(button.let_go(), ArmOrStop.Outcome.OVERTAKEN, "whatever it is by now")
	button.press("8")
	check_equal([button.let_go(), button.ticket], [ArmOrStop.Outcome.ARM, "8"], "the next press is a new one")


func test_what_happened_before_the_press_does_not_count() -> void:
	var button := _showing_arm()
	button.overtake()
	button.press(TICKET)
	check_equal(button.let_go(), ArmOrStop.Outcome.ARM, "it was shown as arm after that")


func _showing_arm() -> ArmOrStop:
	var button := ArmOrStop.new()
	button.see(true, START_MS)
	button.see(true, SETTLED_MS)
	check_equal(button.shown, ArmOrStop.ARM, "it shows arm")
	return button
