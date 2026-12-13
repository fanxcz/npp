# std.navigation

A small naming facade over the existing deterministic four-way grid BFS
implementation in `std.pathfinding2d`.

| Function | Description |
|---|---|
| navigation_find_path(map, width, height, sx, sy, gx, gy, blocked_tile) | Returns a path handle or 0 |
| navigation_path_length(path) | Number of cells in a route |
| navigation_cell_x(path, map_width, index) | X coordinate of a route cell |
| navigation_cell_y(path, map_width, index) | Y coordinate of a route cell |
| navigation_can_reach(map, width, height, sx, sy, gx, gy, blocked_tile) | Reachability test |
| navigation_destroy(path) | Releases a path handle |

The tilemap handle must be a valid `std.tilemap` grid. The search uses
four-way movement and treats cells equal to `blocked_tile` as impassable.
A returned path handle is owned by the caller and must be released with
`navigation_destroy` (or the matching `pathfinding2d_destroy`) when finished.

This is not a navigation-mesh system: diagonal movement, weighted terrain,
dynamic obstacle updates, steering and hierarchical pathfinding are not
implemented.
