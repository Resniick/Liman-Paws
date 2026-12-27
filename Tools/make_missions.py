"""Writes the missions: what is asked, why, what Kaptan says about it, and what counts.

Run with: Tools/run-editor-script.ps1 -Script Tools/make_missions.py
"""
import os
import sys

import unreal

sys.path.append(os.path.dirname(os.path.abspath(__file__)))
import liman_assets

FOLDER = "/Game/Missions"

CHARM, SHINY, GRAVITY, SPOTS = "Mission.HarborCharm", "Mission.SomethingShiny", "Mission.Gravity", "Mission.GoodSpots"
BANDIT, DISPUTE = "Mission.BazaarBandit", "Mission.TerritorialDispute"
DEEP = "Mission.DeepTurquoise"
AVIATOR = "Mission.CliffsideAviator"

# In the order they are offered.
MISSIONS = [
    dict(
        file="DA_Mission_HarborCharm", tag=CHARM, title="Harbor Charming Offensive", needs=[],
        description="Say hello, rub some legs and get petted ten times around the harbor.",
        purpose="The town is voting on a house for its cats. Whoever has petted a cat votes yes.",
        offer=["First, remind them what a cat is for. Say something, walk up, lean on their legs. Then let them think the petting was their idea.",
               "Ten good pets, and half the harbor is ours. Will you do it?"],
        reminder=["Still charming? Meow first, so they look at you. Then lean on those legs, and don't be proud about it."],
        thanks=["Ten pets! I heard them talking by the boats. Soft as butter, the lot of them."],
        step=(unreal.Objective_CountEvent, "Get petted around the harbor", dict(event_tag="World.Event.Pet", required_count=10))),
    dict(
        file="DA_Mission_SomethingShiny", tag=SHINY, title="Something Shiny", needs=[],
        description="Kemal on the pier and Osman in the tea garden don't care for cats. Bring each of them something shiny.",
        purpose="Two grumpy people are two votes against. A present can change that.",
        offer=["Two of them can't be charmed. Kemal, at the far end of the pier. And Osman, up in the tea garden. Grumpy as wet cats.",
               "But nobody says no to a present. Find something that glitters, and lay it at their feet. One each. Will you?"],
        reminder=["Looking for something shiny? Try where only a cat would climb. The crates at the end of the pier. Behind the stalls in the lane. Up on the fountain."],
        thanks=["Kemal smiled. I saw it with my good eye. And Osman moved his chair, so you would have some shade. That's two more votes."],
        step=(unreal.Objective_WinOverPeople, "Give the grumpy ones something shiny", dict(required_count=2))),
    dict(
        file="DA_Mission_Gravity", tag=GRAVITY, title="Gravity Still Works", needs=[CHARM],
        description="Push eight tea glasses off the tables in the tea garden.",
        purpose="The council says a cat house costs too much. Kaptan wants them to know what a bored cat costs.",
        offer=["Now the council. They say a cat house is too expensive. So let's help them count.",
               "Up in the tea garden they drink from little glasses. Eight of them, over the edge. Slowly. Look someone in the eye while you do it.",
               "A bored cat breaks things. A cat with a house sleeps all day. Even a council can work that out. Will you?"],
        reminder=["Onto a stool, onto the table, and one paw. The ground does the rest. And don't feel bad, they always put out new ones."],
        thanks=["Eight glasses! The council sat for an hour. In the end someone shouted: for heaven's sake, build them a house!"],
        step=(unreal.Objective_CountEvent, "Push tea glasses off the tables", dict(event_tag="World.Event.Broken.Glass", required_count=8))),
    dict(
        file="DA_Mission_GoodSpots", tag=SPOTS, title="The Good Spots", needs=[CHARM, SHINY, GRAVITY],
        description="Lie down and get warm on three cushions: on the quay, up on the terrace and at the end of the pier.",
        purpose="The town said yes. Now a cat has to find the right place, and there is only one way to do that.",
        offer=["They said yes, little one. The whole town. Now they walk around with a measuring tape and ask where to put it.",
               "People measure. We lie down. There are three good spots: the quay, the terrace, and the end of the pier. I've left a cushion in each.",
               "Lie there until you're warm all the way through. Then we'll know. Will you?"],
        reminder=["A cushion on the quay, one on the terrace, one at the end of the pier. Sit still, and let the sun do the work."],
        thanks=["The quay, then. I could have told them that. But they were so quick with their hammers, I didn't have the heart.",
                "Look beside me. Two doors. One for an old cat, and one for you."],
        step=(unreal.Objective_EachOf, "Rest in the good spots", dict(event_tags=["World.Event.Rest.Quay", "World.Event.Rest.Terrace", "World.Event.Rest.Pier"]))),
    dict(
        file="DA_Mission_BazaarBandit", tag=BANDIT, title="Bazaar Bandit & Pest Control", needs=[SPOTS],
        description="Catch four mice in the bazaar. Creep up from behind and jump on them, or swipe them.",
        purpose="The town kept its promise. Now the stall keepers want to know what a cat is good for.",
        offer=["You have a house. Don't get comfortable. The stall keepers say mice are eating the bazaar, and the town built a house for a mouser.",
               "Creep. From behind, low and slow. Then jump, or give them a paw. Walk up like a tourist and you'll see nothing but tail.",
               "You don't have to eat them. I don't, with these teeth. Catch four and let them think about it. Will you?"],
        reminder=["Mice don't look behind them often. Stay low, don't meow, and don't hurry."],
        thanks=["Four! The man with the sacks gave me a whole sardine. I saved you the smell."],
        step=(unreal.Objective_CountEvent, "Catch mice in the bazaar", dict(event_tag="World.Event.Caught.Mouse", required_count=4))),
    dict(
        file="DA_Mission_DeepTurquoise", tag=DEEP, title="Deep Turquoise", needs=[SPOTS],
        description="Swim out and catch three sea bream. Dive with the stalk button, and come up before your breath runs out.",
        purpose="Kaptan has not had a fresh fish since his swimming days.",
        offer=["When I was young I swam after my own supper. Yes, swam. A harbor cat that won't get wet is only a town cat.",
               "The bream run off the pier. Jump in, dive, and give one a paw. Then another. Come up when your chest burns.",
               "Three of them. One for you, one for me, and one for me. Will you?"],
        reminder=["Off the pier and down. They're quick, but you're quicker if you don't stop to think about the water."],
        thanks=["Three bream! Look at you, dripping all over my crate. I have not been this happy since the fish cart tipped over."],
        step=(unreal.Objective_CountEvent, "Catch sea bream", dict(event_tag="World.Event.Caught.Fish", required_count=3))),
    dict(
        file="DA_Mission_CliffsideAviator", tag=AVIATOR, title="Cliffside Aviator", needs=[SPOTS],
        description="Take the hang glider on top of the mountain and catch five golden feathers in the air.",
        purpose="Kaptan always wanted to fly. Now his knees say no.",
        offer=["Do you know what is on top of the mountain? Some tourist left a wing there. With cloth on it.",
               "I looked at it for a whole summer. Never dared. Five golden feathers drift over this town. Catch them for me.",
               "Lean into the warm air when you sink. It smells of dust and it goes up. Will you?"],
        reminder=["Up the path behind the upper quarter. Warm air over the square, the wood, the beach and the sea. Dive with the stalk button."],
        thanks=["All five! I watched from my crate. You looked like a very small, very smug eagle."],
        step=(unreal.Objective_EachOf, "Catch the five feathers", dict(event_tags=["World.Event.Feather." + n for n in ("Summit", "Wood", "Quay", "Beach", "Sea")]))),
    dict(
        file="DA_Mission_TerritorialDispute", tag=DISPUTE, title="Territorial Dispute", needs=[], giver="Pasha",
        description="Pasha has taken the best corner of the square, and he wants a fight. Talk to him.",
        purpose="A cat with a town has to hold on to a bit of it.",
        offer=["Well, well. The new one. This is my corner, and that is my sun on it.",
               "Want it? Then we settle it like cats. When my paw goes up, block me or jump back. When I wobble, get your swipe in.",
               "No claws. We're not dogs. Well?"],
        reminder=["Still want my corner? Watch the paw."],
        thanks=["All right, all right. Keep the corner. I was done with it anyway. ...The left side of it."],
        step=(unreal.Objective_CountEvent, "Beat Pasha in the square", dict(event_tag="World.Event.Standoff.Won", required_count=1))),
]


def tags(names):
    made = unreal.GameplayTagContainer()
    made.import_text("(GameplayTags=(" + ",".join(f'(TagName="{name}")' for name in names) + "))")
    return made


def make(file, tag, title, needs, description, purpose, offer, reminder, thanks, step, giver="None"):
    path = f"{FOLDER}/{file}"
    liman_assets.clear_for(path)
    factory = unreal.DataAssetFactory()
    factory.set_editor_property("data_asset_class", unreal.MissionDataAsset)
    asset = unreal.AssetToolsHelpers.get_asset_tools().create_asset(file, FOLDER, unreal.MissionDataAsset, factory)
    kind, says, values = step
    objective = unreal.new_object(kind, asset)
    objective.set_editor_property("description", says)
    for name, value in values.items():
        if name == "event_tag":
            value = liman_assets.tag(value)
        elif name == "event_tags":
            value = [liman_assets.tag(each) for each in value]
        objective.set_editor_property(name, value)
    for name, value in dict(mission_tag=liman_assets.tag(tag), title=title, description=description, purpose=purpose, offer=offer,
                            reminder=reminder, thanks=thanks, prerequisite_tags=tags(needs), objectives=[objective],
                            music_mood=liman_assets.tag("Music.Mood.Ambient"), giver_id=giver).items():
        asset.set_editor_property(name, value)
    liman_assets.save(asset, path)


for mission in MISSIONS:
    make(**mission)
unreal.log("make_missions done")
