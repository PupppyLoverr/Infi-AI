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

local function glyph_node(c, code: string, shown: () -> boolean, over: boolean): Node
	return ui.svg {
		code = code,
		w = M.SIZE,
		h = M.SIZE,
		absolute = over,
		left = if over then 0 else nil,
		top = if over then 0 else nil,
		tint = c.ink,
		opacity = function()
			return if hovering:get() and shown() then spec.INK_ALPHA else 0
		end,
	}
end

local function light(id: string, key: string, glyph: string, action: string | () -> ()): Node
	local c = spec.COLORS[key]
	-- The Terminal's glass is dark: the dark grey.
	local function grey()
		return spec.COLORS.inactive_dark
	end
	return ui.div {
		id = "light:" .. id,
		w = M.SIZE,
		h = M.SIZE,
		rounded = "$radius.full",
		bg = function()
			if not lit() then
				return grey().fill
			end
			return if pressed:get() == id then c.pressed else c.fill
		end,
		border = spec.RIM,
		border_color = function()
			return if lit() then c.rim else grey().rim
		end,
		items = "center",
		justify = "center",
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
		glyph_node(c, spec.GLYPHS[glyph], function()
			return glyph ~= "maximize" or not ui.window.maximized:get()
		end, false),
		-- Zoom's restore glyph, over it while the window is maximized.
		if glyph == "maximize"
			then glyph_node(c, spec.GLYPHS.restore, function()
				return ui.window.maximized:get()
			end, true)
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
