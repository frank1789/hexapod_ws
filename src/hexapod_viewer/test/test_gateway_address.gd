extends "res://test/suite.gd"

const GatewayAddress := preload("res://gateway_address.gd")


func test_what_a_person_may_type() -> void:
	for typed in ["robot", " robot:8090 ", "robot:8090/", "http://robot:8090/", "http://robot:8090", "ws://robot:8090/ws"]:
		check_equal(GatewayAddress.url_of(typed), "ws://robot:8090/ws", typed)
	check_equal(GatewayAddress.url_of("192.168.1.63:9000"), "ws://192.168.1.63:9000/ws", "another port")
	check_equal(GatewayAddress.url_of("[fd7a::1]"), "ws://[fd7a::1]:8090/ws", "IPv6")
	check_equal(GatewayAddress.url_of("https://robot.example"), "wss://robot.example/ws", "encrypted")


func test_no_host_no_url() -> void:
	for typed in ["", "  ", ":8090", "http://", "two words"]:
		check_equal(GatewayAddress.url_of(typed), "", "'%s'" % typed)


func test_the_page_says_where_it_came_from() -> void:
	check_equal(GatewayAddress.url_of_page("http:", "robot:8090"), "ws://robot:8090/ws", "plain")
	check_equal(GatewayAddress.url_of_page("https:", "robot.example"), "wss://robot.example/ws", "encrypted")


func test_a_file_is_on_the_same_port() -> void:
	check_equal(GatewayAddress.file_of(GatewayAddress.url_of("robot"), "/points.pts"), "http://robot:8090/points.pts", "plain")
	check_equal(GatewayAddress.file_of(GatewayAddress.url_of("https://robot.example"), "/points.pts"),
			"https://robot.example/points.pts", "encrypted")
	check_equal(GatewayAddress.file_of("ws://[fd7a::1]:8090/ws", "/points.json"), "http://[fd7a::1]:8090/points.json", "IPv6")
