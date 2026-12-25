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
        -- Stark's questions menu (ROM 0xFF920) offers one topic, "Tell me about
        -- Michael's last Shadowrun.", answered by the elven-tomb page (0xFF934).
        -- Copy Rianna's menus so her own subject list stays unchanged.
        local menus = {}
        for menu_id, menu in pairs(content.menus.profiles["runner.rianna"]) do
            menus[menu_id] = menu
        end
        menus.subjects = {
            title_key = "runner.stark.subject.title",
            choice_label_keys = {
                michael_last_shadowrun = "runner.stark.subject.option.michael_last_shadowrun",
            },
        }
        content.menus.profiles["runner.stark"] = menus
        require("dialogue").runner_conversation("stark").subject = {
            title_key = "runner.stark.subject.title",
            option_order = { "michael_last_shadowrun" },
            options = {
                michael_last_shadowrun = "runner.stark.subject.option.michael_last_shadowrun",
            },
            responses = {
                michael_last_shadowrun = {
                    "runner.stark.subject.michael_last_shadowrun.page_0",
                },
            },
        }
    end,
}
