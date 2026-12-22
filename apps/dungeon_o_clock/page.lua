-- The page of the game under a closed overlay: the paper is painted and every widget under the box repaints
-- its piece, all in `du`, with no wash of the kernel.

local M = {}

local widgets_of, map_of, mark_partial, ui = nil, nil, nil, nil

function M.install(widgets, map_canvas, mark, screen)
  widgets_of, map_of, mark_partial, ui = widgets, map_canvas, mark, screen
end

function M.cover(x, y, w, h)
  if x == nil or y == nil or w == nil or h == nil then return end
  local caps = ui.caps()
  local W, H = (caps ~= nil and caps.width) or 540, (caps ~= nil and caps.height) or 960
  local x0, y0 = math.max(0, x), math.max(0, y)
  local x1, y1 = math.min(W, x + w), math.min(H, y + h)
  if x1 <= x0 or y1 <= y0 then return end
  ui.rect(x0, y0, x1 - x0, y1 - y0, 15)
  local widgets = widgets_of()
  local map_canvas = map_of()
  for i = 1, #widgets do
    local widget = widgets[i]
    local box = widget ~= nil and widget:caps() or nil
    if box ~= nil then
      local cx0, cy0 = math.max(x0, box.x), math.max(y0, box.y)
      local cx1, cy1 = math.min(x1, box.x + box.width), math.min(y1, box.y + box.height)
      if cx1 > cx0 and cy1 > cy0 then
        local bx, by, bw, bh = cx0 - box.x, cy0 - box.y, cx1 - cx0, cy1 - cy0
        if widget == map_canvas then
          mark_partial({ bx, by, bw, bh })
        else
          widget:invalidate(bx, by, bw, bh)
        end
      end
    end
  end
end

return M
