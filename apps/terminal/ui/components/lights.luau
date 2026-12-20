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
local classic = ui.shared("classic_window_controls", true):peek()

-- Neutral Linux chrome. Draw only the symbol; keep the exact same hit boxes.
local function plain_svg(mark: string): string
	return "<svg xmlns='http://www.w3.org/2000/svg' width='14' height='14' viewBox='0 0 14 14'><path fill='none' stroke='white' stroke-width='1.3' stroke-linecap='round' stroke-linejoin='round' d='" .. mark .. "'/></svg>"
end

local plain = {
	close = plain_svg("M4 4l6 6M10 4l-6 6"),
	minimize = plain_svg("M4 7h6"),
	maximize = plain_svg("M4 4h6v6H4z"),
	restore = plain_svg("M3.5 5.5h5v5h-5zM5.5 5.5v-2h5v5h-2"),
}

local function lit(): boolean
	return hovering:get() or ui.window.active:get()
end

-- One state of the light as a whole svg (its shape, rim, fill and glyph), shown
-- while `shown()` holds; these SVGs are shared generated original artwork.
local function state_node(code: string, shown: () -> boolean, tint: string?): Node
	return ui.svg {
		code = code,
		tint = tint,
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
			if pressed:get() == id then
				return 0.8
			end
			return if classic or lit() then 1 else 0.55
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
			return classic and not lit()
		end),
		state_node(set.active, function()
			return classic and lit() and not hot()
		end),
		state_node(set.hover, function()
			return classic and hot() and not maximized()
		end),
		if classic and kind == "maximize"
			then state_node(set.restore_hover, function()
				return hot() and maximized()
			end)
			else nil,
		if not classic then state_node(plain[kind], function()
			return not maximized()
		end, "$text.primary") else nil,
		if not classic and kind == "maximize" then state_node(plain.restore, maximized, "$text.primary") else nil,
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
