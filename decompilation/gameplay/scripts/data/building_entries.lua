-- Consolidated ROM-derived building door entry table (ROM 0x1FD80..0x20634).
-- mode="exit_prompt": stays on street (ROM $FFF0D6=0 -> D6=-1); generic office
-- scenes 21..43 remain reachable only on active non-package runs (ROM 0x1EEDC).
local function door(id, mode, speaker, profile, pages, pickup, dropoff, choice, gate)
    return {
        id = id, mode = mode, speaker_id = speaker, text_profile = profile,
        pages = pages, pickup = pickup, dropoff = dropoff, choice = choice, gate = gate,
    }
end

local Entries = {
    [0] = { -- Downtown Seattle
        event_1 = door("downtown_site_08_icarus_descending", "entry_gated", "salish_sinsearach_guard", "salish.sinsearach", {
            "<Icarus Descending is a high-class restaurant in the elven part of Downtown.||You have heard many times how culturally biased the management is toward humans, something only a prestigious establisment can get away with.||A burly elven bouncer stands guard at the door.>",
        },
            "Well, round-ear.||Can you complete a simple task like delivering this package?||I doubt it.||<He shoves the package into you, and steps back.>",
            "Do you have the package, breeder?||Or have you lost it?||<He grabs the package from you, checks it, and begrudingly pays for your service.>",
            nil, {
                kind = "icarus_bouncer", menu = "icarus_bouncer", info_menu = "icarus_bouncer_info",
                rep_ok = "<The elven bouncer sizes you up.>||So, this is the Joshua that's tripping tongues.||You should know we don't like to serve your type, but you seem to know how to take care of yourself.||<He steps aside and lets you enter.>",
                caleb_ok = "How's it feel to have friends in high places?||Hurry up, and go on in.  You're scaring away the good folk who belong here!",
                elf_ok = "<The elven bouncer looks you over with obvious contempt, then gazes at your elf companion.>||Normally, we frown on breeders here, but since you're with family, I guess we can seat you.",
                refused = "Yeah, I bet you would, breeder.||Do you have a reservation?||<Before you can answer, he continues.>||I thought not.  We are quite full this evening.||Try back later, like next century.",
                leave = "<The bouncer looks rather pleased now that you are leaving.>",
                info_none = "Go away.||<The bouncer looks rather pleased now that you are leaving.>",
                info_prompt = "Speak fast, human.",
                info_caleb_known = "<The pouncer studies you with discomfort.>||Joshua, right?  Mr. Brightmore said to send you back to his booth when you came, so hop to it, little man.||And don't be causing any problems!",
                info_caleb_unk = "Even if Mr. Brightmore were here, and I'm not saying he is, I don't think you've got anything he'd be interested in seeing.||Why don't you hit the road, human?",
                info_owlfeather = "The AmerIndian Ranger?||He comes in every now and again when he wants some high culture.||He spends most of his time in the wilderness, though.||Now I'm asking you nicely to leave, human scum.",
                info_ellisia = "What does a round-ear like you know about Ellisia?||He was one of the first elven heroes, but most elves won't talk about Ellisia.||You'd best whisper that name before you upset the wrong people.||<The bouncer refuses to elaborate further.>",
            }), -- ROM 0x1FE98 / 0x222DA / 0x2235C
        event_4 = door("downtown_site_06_mitsuhama", "exit_prompt", "aragorn_mitsuhama_narrator", "salish.owlfeather", {
            "<You enter the Seattle Corporate office of Mistuhama Computer Technologies.||The entryway is quite stunning, with holos displaying many robotic devices Mitsuhama has recently developed.>",
            '<Entering the lobby, you are accosted by Corporate Security.||Upon discovering you have no business there, you are "escorted" out.>',
        },
            "You the runner?||Here, catch!||<The guard throws the package at you and goes back to his job.>",
            "<The guard takes the package and examines it to make sure it's contents are safe.||Satsified, he transfers nuyen to your credstick account and shows you the way out.>"), -- ROM 0x1FF26
        event_5 = door("downtown_site_05_fuchi", "exit_prompt", "fuchi_offices_narrator", "penumbra.fuchi", {
            "<This is the Downtown branch office of Fuchi Industrial Electronics.||A guard sits behind the front desk.>",
        },
            "<The guard picks up a package.>||Here, this is what you came for.||Get it outta my sight.",
            "<The guard sighs.>||Another package?||Get over here and take your pay so I can have some peace.", {
            "fuchi_dt_guard",
            "What can you tell me about the Fuchi Corporation?",
            "I'll talk to you later, chum.",
            "<The guard gives a bored look and throws a company pamphlet at you.||You read it quickly and learn Fuchi is a leader in cybertechnology.||Fuchi has marketed three versions of cyberdecks and just completed a prototype of a new cybernetic heart.>",
            "<The guard yawns as you leave.>",
        }), -- ROM 0x1FF62
        event_6 = door("downtown_site_03_space_needle", "greeter", "field_narrator", "field.world_event", {
            "<You enter Seattle's famous landmark, the Space Needle.||It's a popular tourist attraction, but if you've seen one steel and glass structure, you've seen them all.||After riding the elevator, you enter the bar at the top of the tower.>",
        },
            "<The bartender leans forward.>||You must be here for the package.||Take it, I don't wanna' be responsible for it no more!",
            "<The bartender drops a rag and waves you over.>||That's for me.||Here's your nuyen.||Don't spend it all in one place!"), -- ROM 0x1FFBE
    },
    [1] = { -- Puyallup Barrens
        event_0 = door("puyallup_site_08_the_wanderer", "greeter", "field_narrator", "field.world_event", {
            "<This is the Wanderer.||This fairly quiet bar averages about one fight every three hours.>",
        },
            "<You enter and approach the bartender.>||Here's the package.||You'll be paid when it makes it to it's destination safely.",
            "<The bartender sees the package and waves you over.>||Is that it?||Sure took your sweet time.||Here's your payment and I hope ya' don't expect a tip!",
            nil, {
                kind = "random_bar_fight",
                threshold = 75,
                fight_scene = 1,
                fight_seq = "frag_grenade_bar_fight",
                fight_actors = 3,
                fight_text = "<It appears one of those fights is happening now.||You are swept up in a wild melee that moves outside the bar.>",
            }), -- ROM 0x2034C-0x20386
        event_2 = door("puyallup_site_06_ares_macrotechnology", "exit_prompt", "field_narrator", "field.world_event", {
            "<Ares Macrotechnology is a megacorp that specializes in both military and consumer weaponry.>",
            "<The receptionist tells you to visit their store in the Redmond Barrens and goes back to her work.>",
        },
            "<The receptionist hands a package to you.>||Please sign for it and it's all yours.||<You scrawl a fake name and move on.>",
            "<The receptionist takes the package and looks it over.||Happy, she transfers nuyen to your credstick account and wishes you a good day.>"), -- ROM 0x202DA
        event_3 = door("puyallup_site_07_riannons_magic_shop", "exit_prompt", "field_narrator", "field.world_event", {
            "<You enter Riannon's magic shoppe.||A withered old crone with only three teeth in her mouth stands behind the counter.>||I've magic like you've never seen, boy-o.||Come closer, and look at my wares...",
        },
            "You here to deliver my package?||If so, step up!||<She hands you a wrapped package.>||Now git!||Go on, git!",
            "Is that my package I see you pawing!||Give it to me this instant!||<The warty hag claws at the package.||She seems crazed, until she peeks inside.||Now, strangely tranquil, she pays your fee.>"), -- ROM 0x1FB54
        event_4 = door("puyallup_site_05_underground_93", "entry_gated", "field_narrator", "field.world_event", {
            "<Underground 93 is known as the wildest bar in the sprawl.||A troll bouncer screens the clientele and tosses anyone who gives him lip.>",
        },
            "<You tell him you're here to pick up the package.>||Here package.||Now go!",
            "<You give the bouncer the package.||He nonchalantly places it under a counter and gives you your pay.>",
            nil, {
                kind = "underground_bouncer",
                menu = "underground_93_entry",
                cover_menu = "underground_93_cover",
                leave = "Bye.",
                rep_ok = "I know you.||You Joshua!||You got good rep.||Step inside.",
                ask = "Want in?||Don't know you.||Gimme 100 creds and then you get in.||You gonna pay?",
                pay_label = "Easy money, chummer.  I'll pay.",
                fee = 100,
                paid = "Step inside.",
                no_money = "You no got 'nuff creds!||Bye.",
                refuse = "Leave now, before it get rough for you.||Come back when have good rep.",
            }), -- ROM 0x2038A, cmds 0x55 (0x22296) & 0x56 (0x222BA)
        event_5 = door("puyallup_site_04_crime_mall", "exit_prompt", "field_narrator", "field.world_event", {
            "<This abandoned mall was looted into desolation long ago.||Now criminals have set up shop in the vacant store fronts to fence their wares.||Lone Star regularly raids the place, but it's usually only the customers who get nabbed!>",
        },
            "<The thug looks you over with disgust and begrudgingly hands you a package.>||Do this right or you're dead drek!!",
            "It's about fraggin' time that got here!!||<He speedballs a credstick at you in an attempt to put out an eye.||You catch it with a grin and stroll off.>",
            nil, {
                kind = "crime_mall",
                menu = "crime_mall_browse",
                weapons = '<You head toward the weapon stalls.||The "proprietor\'s" lumpy overcoat seems to be concealing more arms than are displayed!>',
                software = "<You approach a sickly pale elf with an old sim-sense unit strapped to the base of his skull.||Eventually, his eyes focus at some point close to where you are standing.||He drones out a monotone sales pitch as he shows you his collection.>",
                raided = "<This area has been raided recently as evidenced by the newer scorch marks and bullet holes.||Maybe you should try back later.>",
                leave = "<Discretion wins the judgement battle as you slip back out into the Barren night.>",
            }), -- ROM 0x1FAE2, cmds 0x23 (0x219DA) & 0x24 (0x219EA)
        event_6 = door("puyallup_site_09_dr_bobs_quickstitch", "exit_prompt", "field_narrator", "field.world_event", {
            '<This is one of those "Dr. Bob\'s Quickstitch Clinics."||Also known as "Ripper Clinics", these places are good for quick patch ups.||You walk up to the attending nurse.>',
        },
            "<A nurse comes over.>||You're the one sent to deliver the package, right?||Here, take it, and be careful out there.",
            "<An orderly appears.>||Oh, there's the package I've been waiting for!||What took so long!||I could have gotten it myself!||<He pays you and leaves.>",
            nil, {
                kind = "dr_bobs",
                menu = "dr_bobs_services",
                services = "Please step this way.",
                leave = "As you wish.||Be careful out there.",
            }), -- ROM 0x1F9BC, cmd 0x3D (0x21EE8)
        event_9 = door("puyallup_site_11_orc_gang_hideout", "exit_prompt", "field_narrator", "field.world_event", {
            "<Entering a deserted store, you see an ork gang member playing with a switchblade.>||You're on dangerous ground, chummer!||This is the ork's home turf!",
            "Get your pathetic carcass outta here, before I lose my self-control.",
        },
            "<An ork gang member eyes you suspiciously, then tosses you the package.>||Take it and get lost!",
            "<An ork gang member grabs the package and tosses your nuyen at your feet.>||Now beat it!"), -- ROM 0x203C8
    },
    [2] = { -- Redmond Barrens
        event_3 = door("south_industrial_frontage", "exit_prompt", "hollywood_correctional_guard", "field.world_event", {
            "<The entrance to the Shiawase Atomics Nuclear Plant is heavily guarded.||It supplies much of the energy for Seattle and is the constant target of terrorist attacks.>",
            "<A guard approaches.>||You have no business here.||Beat it before I open fire.",
        },
            "You the runner?||Here, catch!||<The guard throws the package at you and goes back to his job.>",
            "<A guard grabs the package, waves a geiger counter over it, nods, and drops your payment as he retreats.>"), -- ROM 0x20446
        event_5 = door("jackals_lantern_frontage", "greeter", "field_narrator", "field.world_event", {
            "<The Jackal's Lantern serves as a hangout for the Halloweener street gang.||It is a disgusting bar and many think twice before entering for fear of gang harrassment.>",
        },
            "<A Halloweener struts up.>||So, you're the mule they sent for us.||Here's the stuff.||Now git, mule!",
            "<A Halloweener walks up and pushes you.>||What the frag took you so long?||I'm not used to waiting!||<You think he may attack, but instead he grabs the package and tosses you your payment.>"), -- ROM 0x204AE
        event_7 = door("rats_nest_shelter", "exit_prompt", "lone_star_station_narrator", "penumbra.lone_star", {
            "<Lone Star has this area cordoned off.||Badges swarm the area with serious intensity.||You decide it would be wise to leave until the heat dies down.>",
        },
            "<A Lone Star grunt approaches.  He questions your identity, then hands over a package.>",
            "<A well-dressed elf enters behind you.>||Do you have my package?||<You hand him the package, and he gives you the payment.>||My employer thanks you."), -- ROM 0x20510
        event_9 = door("redmond_halloweener_shack", "exit_prompt", "field_narrator", "field.world_event", {
            "<Entering an abandoned shack, you are accosted by a member of the Halloweener gang.>||If you wanna live, you better have a real good reason to be here!",
            "See ya around.||Heh, heh, heh.",
        },
            "<A Halloweener struts up.>||So, you're the mule they sent for us.||Here's the stuff.||Now git, mule!",
            "<A Halloweener grabs the package and tosses you your payment.>||See ya around."), -- ROM 0x20554
    },
    [3] = { -- Penumbra District
        event_2 = door("penumbra_site_02_fuchi", "exit_prompt", "fuchi_offices_narrator", "penumbra.fuchi", {
            "<You approach the corporate office entrance of Fuchi Industrial Electronics.||A camera with an ID pad looks down at you.||It appears Fuchi screens its visitors before they enter the office.>",
            "<A stern voice demands you state your business.||Lacking any real reason to enter, the guard switches off the intercom, and you return to the street.>",
        },
            "<The door opens and a guard gives you a package.>||This is extremely valuable.||If you don't deliver it, I'll hunt you down myself, worm!",
            "<The door opens.||A guard snatches the package and hands you your nuyen.>"), -- ROM 0x2016C
        event_3 = door("penumbra_site_03_mitsuhama", "exit_prompt", "aragorn_mitsuhama_narrator", "salish.owlfeather", {
            "<This is the Downtown branch office of Mitsuhama Computer Technologies.||There is a young guard behind the front desk.>",
        },
            "<The young guard hands you a package.>||Take good care of this!",
            "Wow, another package!||I wonder what this one is!||Maybe it's that new technology I was hearing about the other day!||Do you know what it could be?", {
            "mitsuhama_pen_guard",
            "What can you tell me about Mitsuhama?",
            "I'll talk to you later, chum.",
            "<The guard leans forward and begins talking very excitedly.>||Mitsuhama is one of the largest Megacorporations in the world!||Why, just last week I overheard two executives say that they were responsible for over a hundred million lives!",
            "<The guard waves goodbye.>",
        }), -- ROM 0x201AA
        event_4 = door("penumbra_site_10_eye_fivers", "exit_prompt", "field_narrator", "field.world_event", {
            "<This old warehouse has the Eye-Fiver logo spray-painted on it.||Next to the door is a young punk in a leather jacket.>||You better cut out of here, Jack, before I cut something outta' you!",
            "Later, chump.",
        },
            "<The punk tosses you a package.>||Here's your stuff, chummer.  Now split!",
            "<The punk snatches the package and hands over your nuyen.>||Later, chump."), -- ROM 0x201E8
        event_5 = door("penumbra_site_06_big_rhino", "greeter", "field_narrator", "field.world_event", {
            "<This restaurant is called The Big Rhino.||It specializes in ork gourmet dishes and is actually quite popular with those who can stomach dishes like live worms and sprouts.>",
        },
            "<An ork politely approaches you.||Once told why you're here, he hands over the package.>",
            "<An ork maitre d' asks if he can seat you.||You give him the package and he pays you for your efforts.>"), -- ROM 0x2021C
    },
    [4] = { -- Council Island
        event_1 = door("council_friendship_restaurant", "greeter", "field_narrator", "field.world_event", {
            "<The Friendship Restaurant is the island's tourist trap.||The prices are a bit steep, but the food is very fresh and quite good.>",
        },
            "<A pretty elven waitress slips away from her customers long enough to pass you the package.||She gives you a wink and a smile and goes back to work...|which is what you should be doing!>",
            "<The owner greets you at the door.||You exchange the package for your payment, and she throws in a small bag of take-out for your troubles.>"), -- ROM 0x2009E
        event_5 = door("council_ork_embassy", "exit_prompt", "field_narrator", "field.world_event", {
            "<This is the Ork Embassy Building.||A well-groomed ork (his hair is combed) greets you.>||Welcome, my friend.  I am Ambassador Crumbley.||Would you like for me to show you around?",
        },
            "<An ork politely approaches you.||Once told why you're here, he hands over the package.>",
            "<The door opens.||A guard snatches the package and hands you your nuyen.>", {
            "ork_embassy_tour",
            "Yes.",
            "No.",
            "<He tours you through the building.  Other orks greet you, smiling pleasantly.||Later, you sample some ork cuisine in the kitchen. Insects are rather good when prepared properly.>",
            "Goodbye, my friend.  Come and visit anytime.",
        }), -- ROM 0x200E4
    },
    [5] = { -- Renraku Arcology
        event_1 = door("frag_grenade_arcology", "entry_gated", "club_penumbra_doorman", "club.penumbra", {
            "<The Frag Grenade is Renraku's attempt at counter-culture.||This is the place Renraku employees go to blow off steam.||As a result, things can get rough in here.>",
        },
            "<You go up to the bouncer, and ask for the package.||He gives it to you, no problems.>",
            "<You give the bouncer the package.||He nonchalantly places it under a counter and gives you your pay.>",
            nil, {
            kind = "frag_bouncer",
            fight_scene = 5,
            fight_seq = "frag_grenade_bar_fight",
            fight_actors = 3,
            fight_text = "<In fact, a fight is happening now!||You accidentally draw attention and become involved.>",
            menu = "frag_grenade_bouncer",
            prompt = "<The bouncer stops you from entering.>||25$ to get in.",
            fee = 25,
            paid = "OK.  Go on in.",
            no_money = "You ain't got it, huh?||Well, go get some then!||<He shoves you out the door.>",
            refuse = "Fine by me.||Go somewhere else then.",
        }), -- ROM 0x205B6, cmds 0x53 (0x2223E) & 0x54 (0x22276)
        event_6 = door("renraku_offices_frontage", "exit_prompt", "renraku_offices_narrator", "renraku.offices", {
            "<Renraku Computer Systems.||One of the most powerful Megacorporations in Seattle, and also one of the most feared.||A guard stops you from entering.>||State your business, citizen.",
            "<Not having a good reason, he points his gun at you and suggests you leave.||Now.>",
        },
            "<The guard picks up a package.>||Here, this is what you came for.||Get it outta my sight.",
            "<You tell him you have a package for him.||He gestures to another guard, who takes it, pays you, and shows you the way out.>"), -- ROM 0x205F4
    },
    [6] = { -- Salish-Shidhe
        event_0 = door("salish_owlfeather_ranger_lodge", "exit_prompt", "david_owlfeather", "salish.owlfeather", {
            '<As you enter the tribal council building a Ranger approaches you.||His ID tag reads:  "D. Owlfeather".>||How can I help you this fine day?',
        }), -- ROM 0x1FD80
    },
}
-- ROM 0x2003C -> 0x11C40A: 9 abandoned buildings share one ghoul-warning greeter.
local ABANDONED_PAGES = { "<You enter an abandonded building.||Ghouls tend to gather here, packs of them, waiting for some fresh meat.||Entering the foul place, you smell the stench of rotted flesh and hear the sound of movement....>" }
for _, slot in ipairs({ {0,8}, {0,9}, {1,8}, {1,10}, {2,8}, {2,10}, {3,7}, {3,8}, {3,9} }) do
    Entries[slot[1]]["event_" .. slot[2]] = door(
        "abandoned_s" .. slot[1] .. "_e" .. slot[2], "greeter",
        "field_narrator", "field.world_event", ABANDONED_PAGES)
end
-- ROM 0x110CCE and 0x110CE2: describe the restaurant before package dialogue.
Entries[3].event_5.introduce_package_dialogue = true

return Entries
