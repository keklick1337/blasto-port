-- Script COPYCR (OBJ) of the item BABANTM in PATHS.
-- Runs on the two ants that hang on babe 16 in "BABANTM": they show in every frame the same moment of the animation
-- as she does, so that the three walk in step.
script("COPYCR", "OBJ", function(self, s)
    s:set_script_name("copycr")
    while true do
        self.anim_frame = self.creator.anim_frame
        self.anim_next_frame = self.creator.anim_next_frame
        s:wait(1)
    end
end)
