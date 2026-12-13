-- Internet host setup ("INet Host screen", offset 0). The native iscreen keeps
-- the host name input, proxy trigger and the OK/back/resolve events. The layout
-- owns the title/labels and the live host/IP/proxy strings. The proxy server
-- and port rows switch to palette text (element terrain = -1) while the proxy
-- trigger is NO; `native_terrain` follows the live element draw mode.
return [=[
name = "server_host"
width = 800
height = 600

[[widgets]]
id = "title"
kind = "label"
x = 0
y = 20
w = 800
h = 32
text = "server_host.title"
font = 0
terrain = 4
level = 150
align = "center"
native_object = "TitleStr"
focusable = false

[[widgets]]
id = "host_name_label"
kind = "label"
x = 0
y = 100
w = 800
h = 32
text = "server_host.host_name"
font = 0
terrain = 2
level = 150
align = "center"
native_object = "HostStr"
focusable = false

[[widgets]]
id = "host_name"
kind = "hitbox"
x = 0
y = 150
w = 800
h = 32
action = "edit_host"
font = 3
space = 1
terrain = 3
level = 150
align = "center"
native_object = "HostNameStr"
native_text = true
focusable = false

[[widgets]]
id = "ip_label"
kind = "label"
x = 270
y = 200
w = 120
h = 32
x_ru = 270
w_ru = 120
text = "server_host.ip"
font = 3
space = 2
terrain = 2
level = 150
native_object = "IP_Str"
focusable = false

[[widgets]]
id = "ip_value"
kind = "label"
x = 420
y = 200
w = 200
h = 32
font = 3
space = 2
terrain = 2
level = 150
native_object = "IP_Addr"
native_text = true
focusable = false

[[widgets]]
id = "proxy_label"
kind = "label"
x = 242
y = 250
w = 180
h = 32
x_ru = 241
text = "server_host.proxy"
font = 3
space = 1
terrain = 2
level = 150
native_object = "ProxyStr"
focusable = false

[[widgets]]
id = "proxy"
kind = "hitbox"
x = 470
y = 250
w = 120
h = 32
x_ru = 490
action = "proxy"
font = 3
space = 1
terrain = 4
level = 150
native_object = "ProxyTrg"
native_text = true
native_center = true
focusable = false

[[widgets]]
id = "proxy_server_label"
kind = "label"
x = 160
y = 300
w = 140
h = 32
text = "server_host.server"
font = 3
space = 1
terrain = 2
level = 150
native_object = "ProxyServerStr"
native_terrain = true
focusable = false

[[widgets]]
id = "proxy_server"
kind = "hitbox"
x = 300
y = 300
w = 220
h = 32
action = "proxy_server"
font = 3
space = 1
terrain = 4
level = 150
native_object = "ProxyServerNameStr"
native_text = true
native_terrain = true
focusable = false

[[widgets]]
id = "proxy_port_label"
kind = "label"
x = 181
y = 350
w = 140
h = 32
text = "server_host.port"
font = 3
space = 1
terrain = 2
level = 150
native_object = "ProxyPortStr"
native_terrain = true
focusable = false

[[widgets]]
id = "proxy_port"
kind = "hitbox"
x = 300
y = 350
w = 150
h = 32
action = "proxy_port"
font = 3
space = 1
terrain = 4
level = 150
native_object = "ProxyPortNumStr"
native_text = true
native_terrain = true
focusable = false

[[widgets]]
id = "ok"
kind = "hitbox"
x = 294
y = 400
w = 100
h = 32
x_ru = 234
text = "server_host.ok"
action = "ok"
font = 0
terrain = 2
level = 150
native_object = "Ok Option"
focusable = false

[[widgets]]
id = "back"
kind = "hitbox"
x = 400
y = 400
w = 160
h = 32
x_ru = 420
text = "server_host.cancel"
action = "back"
font = 0
terrain = 2
level = 150
native_object = "Back Option"
focusable = false
]=]
