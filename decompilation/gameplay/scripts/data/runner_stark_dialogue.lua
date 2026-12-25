-- Stark's Scene 15 contact uses the shared runner conversation (ROM 0xFE6D0 -> row 0xFF8B8).
-- His speaker and menu profiles are installed here because dialogue.lua is at its size cap.
return {
    install = function(content)
        local speakers = content.speakers.profiles
        if speakers.stark ~= nil then
            return
        end
        local hire = speakers.rianna.events
        speakers.stark = {
            name = "Stark",
            text_profile = "runner.stark",
            portrait_alias = "dialogue.portraits.runner.stark",
            events = {
                ["information.opening"] = { continuation_key = "shared.more", title_key = "runner.stark.information.opening" },
                ["information.continuation"] = { continuation_key = "", title_key = "runner.stark.information.continuation" },
                ["hire.insufficient"] = hire["hire.insufficient"],
                ["hire.success"] = hire["hire.success"],
                ["hire.roster_full"] = hire["hire.roster_full"],
            },
        }
        content.menus.profiles["runner.stark"] = content.menus.profiles["runner.rianna"]
    end,
}
