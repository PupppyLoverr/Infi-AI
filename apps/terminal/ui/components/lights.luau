-- The window lights for nexiloop Terminal: close, minimise and zoom, drawn by
-- the app in its titlebar's top-left corner, where the sidebar header and the
-- tab strip already leave them room (sidebar.toggle_left). The window's own
-- Linux buttons are off (Titlebar::Hidden). Every value comes from the shared
-- spec (lights_spec.luau, generated from os/nexiloop/window-controls/spec.json)
-- so they match the lights the toolkit and the compositor draw everywhere
-- else: hovering the group shows each one's glyph, a press darkens it, they
-- grey while the window is inactive until the pointer is on them, and Alt-click
-- on zoom goes full screen.
local theme = require("../theme")
local spec = require("./lights_spec")

local M = {}

M.SIZE = spec.SIZE
M.GAP = spec.GAP
M.LEFT = spec.LEFT
-- Their right edge, for what sits after them.
M.WIDTH = M.SIZE * 3 + M.GAP * 2

local hovering = ui.state("lights_hover", false)
local pressed = ui.state("lights_pressed", "")

local function lit(): boolean
	return hovering:get() or ui.window.active:get()
end

-- One state of the light as a whole svg (its shape, rim, fill and glyph), shown
-- while `shown()` holds; the shapes (square, triangle, circle) can't be a
-- rounded div, so the light is its svg.
local function state_node(code: string, shown: () -> boolean): Node
	return ui.svg {
		code = code,
		w = M.SIZE,
		h = M.SIZE,
		absolute = true,
		left = 0,
		top = 0,
		opacity = function()
			return if shown() then 1 else 0
		end,
	}
end

local function light(id: string, key: string, kind: string, action: string | () -> ()): Node
	local set = spec.LIGHTS[kind]
	local function maximized(): boolean
		return kind == "maximize" and ui.window.maximized:get()
	end
	local function hot(): boolean
		return hovering:get()
	end
	return ui.div {
		id = "light:" .. id,
		w = M.SIZE,
		h = M.SIZE,
		opacity = function()
			return if pressed:get() == id then 0.8 else 1
		end,
		on_press = function()
			pressed:set(id)
		end,
		on_release = function()
			pressed:set("")
		end,
		on_click = function()
			if type(action) == "function" then
				action()
			else
				ui.invoke(action)
			end
		end,
		-- Grey while the window is inactive until the pointer is on the row.
		state_node(set.inactive, function()
			return not lit()
		end),
		state_node(set.active, function()
			return lit() and not hot()
		end),
		state_node(set.hover, function()
			return hot() and not maximized()
		end),
		if kind == "maximize"
			then state_node(set.restore_hover, function()
				return hot() and maximized()
			end)
			else nil,
	}
end

local function zoom()
	if ui.modifiers.alt:peek() then
		ui.invoke("fullscreen_window")
	else
		ui.invoke("zoom_window")
	end
end

function M.Lights(): Node
	return ui.row {
		id = "traffic_lights",
		absolute = true,
		left = M.LEFT,
		top = (theme.titlebar - M.SIZE) / 2,
		gap = M.GAP,
		on_hover = function(inside)
			hovering:set(inside)
			if not inside then
				pressed:set("")
			end
		end,
		light("Close", "close", "close", "close_window"),
		light("Minimise", "minimize", "minimize", "minimize_window"),
		light("Zoom", "zoom", "maximize", zoom),
	}
end

return M
