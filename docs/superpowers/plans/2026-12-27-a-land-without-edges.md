# A land without edges: plan

[Design](../specs/2026-12-27-a-land-without-edges-design.md). Done inline, in this order. Each task ends with the quick tests passing, a commit
and a push.

- [x] 1. `LimanScreen.Look`: pictures of any place from the game itself
- [x] 2. Car and boat: throttle, wheel, reverse, a camera that follows (item 8)
- [x] 3. The glider: worn, running take-off, flare and landing (item 10)
- [x] 4. The tram as a floor to walk on (item 3)
- [x] 5. Layout and terrain: one land, coast, bay, horizon (items 1, 4, 6)
- [x] 6. The road, its bridges and tunnels, and the traffic (item 9)
- [x] 7. The tram line to the city and its stops (item 7)
- [x] 8. The business district (item 5)
- [x] 9. The wood: trees, undergrowth, animals (item 4)
- [x] 10. The beach: what lies on it, and paw prints (item 1)
- [x] 11. Swimming: pose, diving, what there is to see (item 2)
- [ ] 12. Map, documents, speed check, package
  - [x] The map in the book shows both towns, at two scales
  - [x] Documents
  - [x] Speed check (numbers in `VISUAL_STYLE.md`)
  - [ ] Look at the whole map and the gallery once more: the land from above at its old edges, tunnel mouths, a tram on the bay bridge, the steps
        into the sea in the city, the rim of the chess board
  - [ ] New pictures for the README: the city, the wood, the beach, and the map
  - [ ] `Tools/build.ps1 -Merged` and `-Target LimanPaws -Configuration Shipping`
  - [ ] `Tools/package.ps1 -Zip`, then a report to the author with guesses and what to try
