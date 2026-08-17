-- Image texture fill for AviUtl 1.x / ExEdit 0.92.
-- Uses a LuaJIT direct-buffer fast path when available and automatically
-- falls back to ExEdit's standard pixel API.
local M = {}
local has_ffi, ffi = pcall(require, "ffi")
if has_ffi then
  pcall(ffi.cdef, [[
typedef struct AviMojiPixel_ { uint8_t b, g, r, a; } AviMojiPixel;
  ]])
end

local function clamp(value)
  if value < 0 then return 0 end
  if value > 255 then return 255 end
  return math.floor(value + 0.5)
end

local function wrap(value, size)
  value = value % size
  if value < 0 then value = value + size end
  return value
end

local function apply_fast(file, scale, offset_x, offset_y, amount, repeat_texture)
  local mask_w, mask_h = obj.getpixel()
  if not mask_w or not mask_h or mask_w <= 0 or mask_h <= 0 then return true end
  obj.copybuffer("tmp", "obj")
  obj.load("image", file)
  local texture_data, tex_w, tex_h = obj.getpixeldata("alloc")
  if not texture_data or not tex_w or not tex_h or tex_w <= 0 or tex_h <= 0 then
    obj.copybuffer("obj", "tmp")
    return true
  end
  local texture = ffi.cast("AviMojiPixel*", texture_data)
  obj.copybuffer("obj", "tmp")
  local output_data, width, height = obj.getpixeldata()
  if not output_data or width ~= mask_w or height ~= mask_h then return false end
  local output = ffi.cast("AviMojiPixel*", output_data)
  local inverse = 1 - amount
  local center_x, center_y = (width - 1) / 2, (height - 1) / 2
  local tex_center_x, tex_center_y = (tex_w - 1) / 2, (tex_h - 1) / 2
  for y = 0, height - 1 do
    local ty = math.floor((y - center_y - offset_y) / scale + tex_center_y + 0.5)
    for x = 0, width - 1 do
      local tx = math.floor((x - center_x - offset_x) / scale + tex_center_x + 0.5)
      local inside = tx >= 0 and tx < tex_w and ty >= 0 and ty < tex_h
      if repeat_texture then tx, ty, inside = wrap(tx, tex_w), wrap(ty, tex_h), true end
      local dst = output + y * width + x
      if dst.a > 0 then
        if inside then
          local src = texture + ty * tex_w + tx
          dst.b = clamp(dst.b * inverse + src.b * amount)
          dst.g = clamp(dst.g * inverse + src.g * amount)
          dst.r = clamp(dst.r * inverse + src.r * amount)
          dst.a = clamp(dst.a * (inverse + src.a / 255 * amount))
        elseif amount >= 1 then
          dst.b, dst.g, dst.r, dst.a = 0, 0, 0, 0
        else
          dst.b, dst.g, dst.r, dst.a = clamp(dst.b * inverse),
              clamp(dst.g * inverse), clamp(dst.r * inverse), clamp(dst.a * inverse)
        end
      end
    end
  end
  obj.putpixeldata(output_data)
  return true
end

local function apply_standard(file, scale, offset_x, offset_y, amount, repeat_texture)
  if not file or file == "" or scale <= 0 or amount <= 0 then return end
  local mask_w, mask_h = obj.getpixel()
  if not mask_w or not mask_h or mask_w <= 0 or mask_h <= 0 then return end

  obj.copybuffer("tmp", "obj")
  obj.load("image", file)
  local tex_w, tex_h = obj.getpixel()
  if not tex_w or not tex_h or tex_w <= 0 or tex_h <= 0 then
    obj.copybuffer("obj", "tmp")
    return
  end

  obj.pixeloption("get", "object")
  local colors, alphas = {}, {}
  local center_x, center_y = (mask_w - 1) / 2, (mask_h - 1) / 2
  local tex_center_x, tex_center_y = (tex_w - 1) / 2, (tex_h - 1) / 2
  local index = 1
  for y = 0, mask_h - 1 do
    local ty = math.floor((y - center_y - offset_y) / scale + tex_center_y + 0.5)
    for x = 0, mask_w - 1 do
      local tx = math.floor((x - center_x - offset_x) / scale + tex_center_x + 0.5)
      local inside = tx >= 0 and tx < tex_w and ty >= 0 and ty < tex_h
      if repeat_texture then tx, ty, inside = wrap(tx, tex_w), wrap(ty, tex_h), true end
      if inside then
        local r, g, b, a = obj.getpixel(tx, ty, "rgb")
        colors[index], alphas[index] = r * 65536 + g * 256 + b, a
      else
        colors[index], alphas[index] = -1, 0
      end
      index = index + 1
    end
  end

  obj.copybuffer("obj", "tmp")
  obj.pixeloption("get", "object")
  obj.pixeloption("put", "object")
  obj.pixeloption("type", "rgb")
  local inverse = 1 - amount
  index = 1
  for y = 0, mask_h - 1 do
    for x = 0, mask_w - 1 do
      local r, g, b, a = obj.getpixel(x, y, "rgb")
      if a > 0 then
        local packed, texture_alpha = colors[index], alphas[index]
        if packed >= 0 then
          local tr = math.floor(packed / 65536) % 256
          local tg = math.floor(packed / 256) % 256
          local tb = packed % 256
          obj.putpixel(x, y, clamp(r * inverse + tr * amount),
              clamp(g * inverse + tg * amount), clamp(b * inverse + tb * amount),
              clamp(a * (inverse + texture_alpha / 255 * amount)))
        elseif amount >= 1 then
          obj.putpixel(x, y, 0, 0, 0, 0)
        else
          obj.putpixel(x, y, clamp(r * inverse), clamp(g * inverse),
                       clamp(b * inverse), clamp(a * inverse))
        end
      end
      index = index + 1
    end
  end
end

function M.apply(file, scale, offset_x, offset_y, amount, repeat_texture)
  if not file or file == "" or scale <= 0 or amount <= 0 then return end
  if has_ffi then
    local ok, applied = pcall(apply_fast, file, scale, offset_x, offset_y,
                              amount, repeat_texture)
    if ok and applied then return end
    -- A failed direct-buffer attempt may have replaced the object with the
    -- texture. Restore the text before entering the compatible path.
    pcall(obj.copybuffer, "obj", "tmp")
  end
  apply_standard(file, scale, offset_x, offset_y, amount, repeat_texture)
end

return M
