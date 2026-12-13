# `std.pathfinding2d`

Deterministic grid pathfinding for 2D strategy games, tower defense games and tile-based navigation.

## API

- `pathfinding2d_find(map, width, height, start_x, start_y, goal_x, goal_y, blocked_tile) -> i64`: returns a path handle, or 0 when no path exists or the input/allocation is invalid.
- `pathfinding2d_length(path) -> i64`: number of cells in the returned route.
- `pathfinding2d_cell_x(path, map_width, index) -> i64` and `pathfinding2d_cell_y(...)`: decode a route entry into grid coordinates; invalid lookups return -1.
- `pathfinding2d_can_reach(...)`: reachability check without keeping the route.
- `pathfinding2d_destroy(path)`: releases a returned path handle.

The route includes both endpoints. A start equal to the goal produces a one-cell route. Every move is cardinal (left, right, up or down); diagonal movement is not used. All cells whose tile ID equals `blocked_tile` are impassable, and every other tile ID is walkable. Since all steps have equal cost, breadth-first search returns a shortest route. Direction expansion order is left, right, up, down, so equal-length alternatives are deterministic.

The map must be a valid `std.tilemap` grid, and the start and goal must be in bounds and walkable. The search uses temporary integer-list buffers and frees them before returning; the caller owns the returned path and must release it with `pathfinding2d_destroy` (or `defer pathfinding2d_destroy(path)`). Maximum map size follows `std.tilemap`'s 262,144-cell limit.

## Example

```npp
import std.tilemap
import std.pathfinding2d

fn main() {
    let map = tilemap_create(8, 6)
    if map <= 0 { return }
    defer tilemap_dispose(map)

    let _ = tilemap_fill(map, 8, 6, 1)
    let mut x = 0
    while x < 8 {
        tilemap_set(map, 8, 6, x, 3, 2)
        x = x + 1
    }

    let route = pathfinding2d_find(map, 8, 6, 0, 3, 7, 3, 1)
    if route <= 0 {
        print("No route")
        return
    }
    defer pathfinding2d_destroy(route)

    print("Route cells: " + str_i64(pathfinding2d_length(route)))
}
```

This is unweighted four-way BFS, not weighted A* or a navigation mesh. For weighted terrain, diagonal movement, dynamic obstacle avoidance or very large worlds, use a specialized pathfinder.
