-- The side panel (⌘⇧B, the panel button in the titlebar): a browser, the
-- workspace's changed files with their diffs, and its files, beside the
-- terminals. Read-only by default: it shows changes and never stages or
-- writes them. Built the first time it opens, so a closed panel costs nothing.
local theme = require("../theme")
local state = require("../state")
local sessions = require("../sessions")
local actions = require("../actions")

local M = {}

local WIDTH = 380
local TABS = { { id = "browser", label = "Browser" }, { id = "changes", label = "Changes" }, { id = "files", label = "Files" } }
local CODES = { ["M"] = "Modified", ["A"] = "Added", ["D"] = "Deleted", ["R"] = "Renamed", ["?"] = "New", ["C"] = "Copied" }

local web = ui.web("web:side-panel", { profile = "default" })
local address = ui.state("side_address", "")

-- The workspace: the focused terminal's directory.
local function workspace_dir(): string
	local dir = sessions.cwd_of(actions.current())
	return if dir ~= "" then dir else state.launch_dir
end

function M.refresh()
	ui.invoke("workspace_scan", workspace_dir())
end

local function code_name(code: string): string
	local c = code:gsub(" ", "")
	return CODES[c:sub(1, 1)] or code
end

local function tab_button(tab: { id: string, label: string }): Node
	return ui.button {
		px = 10,
		py = 4,
		rounded = 7,
		bg = function()
			return if state.side_tab:get() == tab.id then "$terminal.wash" else "transparent"
		end,
		hover = { bg = "$terminal.control_hover" },
		on_click = function()
			state.side_tab:set(tab.id)
			if tab.id ~= "browser" then
				M.refresh()
			end
		end,
		ui.text { tab.label, text_size = "$terminal.type.sm", color = "$text.primary" },
	}
end

local function browser(): Node
	return ui.column {
		grow = 1,
		min_h = 0,
		items = "stretch",
		hidden = function()
			return state.side_tab:get() ~= "browser"
		end,
		ui.row {
			px = 8,
			py = 6,
			gap = 6,
			items = "center",
			ui.button { px = 6, on_click = function() web:back() end, ui.text { "‹", color = "$text.primary" } },
			ui.button { px = 6, on_click = function() web:forward() end, ui.text { "›", color = "$text.primary" } },
			ui.button { px = 6, on_click = function() web:reload() end, ui.text { "↻", color = "$text.primary" } },
			ui.input {
				grow = 1,
				min_w = 0,
				h = 26,
				px = 8,
				rounded = 7,
				bg = "$terminal.field.bg",
				text_size = "$terminal.type.sm",
				placeholder = "Address or search (localhost:3000)",
				value = address,
				on_key = function(e)
					if e.key ~= "Enter" then
						return
					end
					local q = address:peek():match("^%s*(.-)%s*$") or ""
					if q == "" then
						return
					end
					local url = q
					if not q:find("^%a[%w+.-]*:") then
						url = if not q:find("%s") and (q:find("%.") or q:find("^localhost"))
							then "http://" .. q
							else "https://duckduckgo.com/?q=" .. q:gsub(" ", "+")
					end
					web:load(url)
					return true
				end,
			},
		},
		ui.overlay {
			grow = 1,
			min_h = 0,
			ui.webview { web = web, absolute = true, left = 0, top = 0, right = 0, bottom = 0 },
		},
	}
end

local function changes(): Node
	return ui.column {
		grow = 1,
		min_h = 0,
		items = "stretch",
		hidden = function()
			return state.side_tab:get() ~= "changes"
		end,
		ui.text {
			function()
				local ws = state.workspace:get()
				if not ws or not ws.root then
					return "Not a Git repository"
				end
				local n = #(ws.changes or {})
				return if n == 0 then "No changes" else `{n} changed file{if n == 1 then "" else "s"} · read-only`
			end,
			px = 12,
			py = 6,
			text_size = "$terminal.type.xs",
			color = "$text.secondary",
		},
		ui.scroll {
			h = 180,
			shrink = 0,
			items = "stretch",
			ui.each(ui.computed(function()
				local ws = state.workspace:get()
				return if ws then ws.changes or {} else {}
			end), function(change)
				return ui.button {
					px = 12,
					py = 4,
					gap = 8,
					items = "center",
					bg = function()
						return if state.side_file:get() == change.path then "$terminal.wash" else "transparent"
					end,
					hover = { bg = "$terminal.control_hover" },
					on_click = function()
						state.side_file:set(change.path)
						ui.invoke("workspace_diff", { dir = workspace_dir(), path = change.path })
					end,
					ui.text { code_name(change.code), w = 64, text_size = "$terminal.type.xs", color = "$text.secondary" },
					ui.text { change.path, grow = 1, min_w = 0, truncate = true, text_size = "$terminal.type.sm", color = "$text.primary" },
				}
			end),
		},
		ui.scroll {
			grow = 1,
			min_h = 0,
			px = 12,
			py = 8,
			bg = "$terminal.pane",
			ui.each(ui.computed(function()
				local text = state.workspace_diff:get() or ""
				local lines = {}
				for line in (text .. "\n"):gmatch("(.-)\n") do
					table.insert(lines, line)
					if #lines >= 4000 then
						break
					end
				end
				return lines
			end), function(line: string)
				local first = line:sub(1, 1)
				return ui.text {
					if line == "" then " " else line,
					font = "$font.mono",
					text_size = "$terminal.type.xs",
					color = if first == "+" then "#3fb950" elseif first == "-" then "#f85149" elseif first == "@" then "#79c0ff" else "$text.primary",
				}
			end),
		},
	}
end

local function files(): Node
	return ui.scroll {
		grow = 1,
		min_h = 0,
		items = "stretch",
		hidden = function()
			return state.side_tab:get() ~= "files"
		end,
		ui.each(ui.computed(function()
			local ws = state.workspace:get()
			return if ws then ws.files or {} else {}
		end), function(entry)
			return ui.button {
				px = 12,
				py = 4,
				on_click = function()
					if entry.dir then
						ui.invoke("workspace_scan", workspace_dir() .. "/" .. entry.name)
					else
						state.side_tab:set("changes")
						state.side_file:set(entry.name)
						ui.invoke("workspace_diff", { dir = workspace_dir(), path = entry.name })
					end
				end,
				ui.text {
					(if entry.dir then "▸ " else "  ") .. entry.name,
					text_size = "$terminal.type.sm",
					color = "$text.primary",
				},
			}
		end),
	}
end

function M.Panel(): Node
	local built = false
	return ui.column {
		w = WIDTH,
		shrink = 0,
		items = "stretch",
		border = 1,
		border_color = "$border.subtle",
		hidden = function()
			return not state.side_panel:get()
		end,
		ui.row {
			h = 46,
			pt = 6,
			px = 8,
			gap = 4,
			items = "center",
			ui.each(ui.computed(function()
				return TABS
			end), tab_button),
		},
		-- Built the first time the panel opens, then kept.
		ui.show(function()
			if state.side_panel:get() and not built then
				built = true
				M.refresh()
			end
			return built
		end, ui.column { grow = 1, min_h = 0, items = "stretch", browser(), changes(), files() }),
	}
end

return M
