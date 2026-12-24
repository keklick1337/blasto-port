-- Script SWITCH1 (TAGGED) of the item COMMON in MATT.
-- A switch like BUTTON, but script_int_b is left as it is; not 0 would keep the picture from changing. No level has
-- one.
script("SWITCH1", "TAGGED", function(self, s)
    return s:jump(at("BUTTON", "make_red_light"))
end)
