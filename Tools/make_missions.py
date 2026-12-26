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
        file="DA_Mission_TerritorialDispute", tag=DISPUTE, title="Territorial Dispute", needs=[BANDIT],
        description="Stare down Pasha, who has taken the best corner of the square. Arch your back at him, and swipe when he is off balance.",
        purpose="A cat with a house has a town to share. Pasha does not share.",
        offer=["Word has got about. Pasha, up in the square, says a cat who sleeps indoors has given up any claim to it.",
               "Arch your back and let him look. When his paw goes up, step back, or stand tall and take it. When he has swung, he sways. That is when.",
               "No claws. We're not dogs. If your nerve goes, walk away, have a wash and try again. Will you?"],
        reminder=["Wait for the paw. Swipe after it, not before. And if you lose your nerve, groom, well out of his sight."],
        thanks=["He lay down? And looked the other way? Little one, from Pasha that is a written apology."],
        step=(unreal.Objective_CountEvent, "Stare down Pasha in the square", dict(event_tag="World.Event.Standoff.Won", required_count=1))),
]


def tags(names):
    made = unreal.GameplayTagContainer()
    made.import_text("(GameplayTags=(" + ",".join(f'(TagName="{name}")' for name in names) + "))")
    return made


def make(file, tag, title, needs, description, purpose, offer, reminder, thanks, step):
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
                            music_mood=liman_assets.tag("Music.Mood.Ambient")).items():
        asset.set_editor_property(name, value)
    liman_assets.save(asset, path)


for mission in MISSIONS:
    make(**mission)
unreal.log("make_missions done")
