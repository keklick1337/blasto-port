-- Script test2 (OBJ) of the item COMMON in PATHS.
-- A test of the makers that nothing uses: prints every message that comes.
script("test2", "OBJ", function(self, s)
    local _
    while true do
        s:wait_message()
        -- param_a: kind of the message, param_b: its first number.
        _, self.param_a, self.param_b = s:receive_message()
        game.debug_print("msgtag", self.param_a)
        game.debug_print("msgdata", self.param_b)
        s:wait(1)
    end
end)
