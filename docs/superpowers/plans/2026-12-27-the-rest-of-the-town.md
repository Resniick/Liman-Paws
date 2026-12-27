# The rest of the town: plan

[Design](../specs/2026-12-27-the-rest-of-the-town-design.md). Done in order, inline. Each task ends with the quick tests
passing, a commit and a push. A box is ticked when that has happened.

Rules that hold for every task: only built-in engine features; tests first for rules and logic; assets made by scripts
in `Tools/`; no heavy tests unless a change is specifically suspected to affect them; nothing about this computer in any
file.

- [x] 1. Chess engine (`Source/LimanPaws/Chess`, plain C++ without Unreal types), perft tests, search
- [x] 2. Network and self-play training (`Tools/chess`), gated versions
- [x] 3. Chess in the town: table, chairs, old man, board on screen
- [x] 4. Ice cream seller
- [x] 5. Swimming, breath, fish, *Deep Turquoise*
- [x] 6. Rides, the tiny boat, the island, the lighthouse to climb
- [x] 7. The land inland: river, bridge, beach, wood, upper quarter, mountain and path
- [ ] 8. Gliding, updrafts, feathers, *Cliffside Aviator*
- [ ] 9. Seagulls and sunbathers
- [ ] 10. The tram
- [ ] 11. The house with the open window
- [ ] 12. The cats' nightclub and its music
- [ ] 13. The highway, the car, the city, pop on the radio
- [ ] 14. Map, README, roadmap, version 1.0, package and check
