extends RefCounted
## Turns what a person types, or where a web page came from, into the URL of the gateway.

const DEFAULT_PORT := 8090
const LOCAL := "localhost:8090"
const PATH := "/ws"


## `robot`, `robot:8090`, `http://robot:8090/` and `ws://robot:8090/ws` are all the same
## place. Empty when there is no host in it.
static func url_of(typed: String) -> String:
	var text := typed.strip_edges()
	var scheme := "ws"
	var mark := text.find("://")
	if mark >= 0:
		if text.left(mark).to_lower() in ["https", "wss"]:
			scheme = "wss"
		text = text.substr(mark + 3)
	var host := text.get_slice("/", 0)
	if host.is_empty() or host.begins_with(":") or host.contains(" "):
		return ""
	# An IPv6 address has colons of its own, inside brackets.
	if not host.substr(host.rfind("]") + 1).contains(":") and mark < 0:
		host += ":%d" % DEFAULT_PORT
	return "%s://%s%s" % [scheme, host, PATH]


## The gateway that served the page this runs in.
static func url_of_page(protocol: String, host: String) -> String:
	return "%s://%s%s" % ["wss" if protocol == "https:" else "ws", host, PATH]


## Where a file of the gateway is, from the URL of its WebSocket: `path` begins with a slash.
static func file_of(url: String, path: String) -> String:
	return "http" + url.trim_prefix("ws").trim_suffix(PATH) + path
