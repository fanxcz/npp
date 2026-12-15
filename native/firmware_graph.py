"""Validated, bounded control-flow graphs for N++ embedded firmware.

The graph contains GPIO actions, delays, and two-way digital input branches.
There are no arbitrary expressions, cycles, hardware writes from the editor,
or implicit network requests.
"""
from pathlib import Path
import json
from firmware_project import PINS, export_source_project

MAX_NODES = 32
KINDS = {"start", "end", "write", "delay", "input"}


def validate(model):
    if not isinstance(model, dict) or set(model) != {"schema", "nodes", "edges", "cycles"} or model["schema"] != 1:
        raise ValueError("Invalid graph schema")
    nodes, edges, cycles = model["nodes"], model["edges"], model["cycles"]
    if type(cycles) is not int or not 1 <= cycles <= 100:
        raise ValueError("Cycles must be 1–100")
    if not isinstance(nodes, list) or not 2 <= len(nodes) <= MAX_NODES or not isinstance(edges, list) or len(edges) > 64:
        raise ValueError("Graph size exceeds limits")
    by_id, ins, outs = {}, set(), set()
    for node in nodes:
        if not isinstance(node, dict) or not {"id", "kind", "x", "y"} <= node.keys():
            raise ValueError("Invalid node")
        ident, kind = node["id"], node["kind"]
        if type(ident) is not int or not 1 <= ident <= MAX_NODES or ident in by_id:
            raise ValueError("Invalid or duplicate node ID")
        if not isinstance(kind, str) or kind not in KINDS or any(type(node[k]) is not int or not 0 <= node[k] <= 4000 for k in ("x", "y")):
            raise ValueError("Invalid node kind or position")
        extra = {"write": {"pin", "high"}, "input": {"pin"}, "delay": {"ms"}}.get(kind, set())
        if set(node) != {"id", "kind", "x", "y"} | extra:
            raise ValueError("Unexpected node properties")
        if kind in ("write", "input"):
            if type(node["pin"]) is not int or node["pin"] not in PINS:
                raise ValueError("Unsupported example GPIO")
            (outs if kind == "write" else ins).add(node["pin"])
        if kind == "write" and type(node["high"]) is not bool:
            raise ValueError("Invalid GPIO level")
        if kind == "delay" and (type(node["ms"]) is not int or not 1 <= node["ms"] <= 2000):
            raise ValueError("Delay must be 1–2000 ms")
        by_id[ident] = node
    if ins & outs:
        raise ValueError("Input and output pins must not overlap")
    starts = [i for i,n in by_id.items() if n["kind"] == "start"]
    ends = [i for i,n in by_id.items() if n["kind"] == "end"]
    if len(starts) != 1 or len(ends) != 1:
        raise ValueError("Exactly one Start and End are required")
    links = {}
    for edge in edges:
        if not isinstance(edge, dict) or set(edge) != {"from", "port", "to"}:
            raise ValueError("Invalid edge")
        a, port, b = edge["from"], edge["port"], edge["to"]
        if type(a) is not int or type(b) is not int or a not in by_id or b not in by_id or a == b or b == starts[0]:
            raise ValueError("Invalid connection")
        allowed = ("high", "low") if by_id[a]["kind"] == "input" else () if by_id[a]["kind"] == "end" else ("next",)
        if not isinstance(port, str) or port not in allowed or (a, port) in links:
            raise ValueError("Invalid or duplicate output connection")
        links[a,port] = b
    for ident,node in by_id.items():
        required = ("high", "low") if node["kind"] == "input" else () if node["kind"] == "end" else ("next",)
        if any((ident,p) not in links for p in required):
            raise ValueError("Connect every output on node " + str(ident))
    visiting, seen = set(), set()
    def visit(ident):
        if ident in visiting:
            raise ValueError("Graph cycles are forbidden; use the bounded repetition count")
        if ident in seen:
            return
        visiting.add(ident)
        for (a,_),b in links.items():
            if a == ident:
                visit(b)
        visiting.remove(ident)
        seen.add(ident)
    visit(starts[0])
    if seen != set(by_id):
        raise ValueError("Unreachable nodes")
    return by_id, links, starts[0], sorted(ins), sorted(outs)


def source(model):
    nodes, links, start, inputs, outputs = validate(model)
    lines = ["// Generated graph. Verify GPIO pinout and use external pull resistors for inputs.",
             "import std.gpio", "import std.tasks", "", "fn run() {"]
    for pin in outputs + inputs:
        mode = "gpio_output" if pin in outputs else "gpio_input"
        lines += [f"    let configured_{pin}: bool = {mode}({pin})",
                  f"    if !configured_{pin} {{", "        return", "    }"]
        if pin in outputs:
            lines.append(f"    gpio_write({pin}, false)")
    lines += ["    let mut cycle: u64 = 0", f"    while cycle < {model['cycles']} {{",
              f"        let mut pc: u64 = {start}", "        let mut budget: u64 = 0",
              f"        while pc != 0 && budget < {MAX_NODES} {{",
              "            let current: u64 = pc", "            pc = 0"]
    for ident,node in sorted(nodes.items()):
        kind = node["kind"]
        lines.append(f"            if current == {ident} {{")
        if kind == "write":
            lines.append(f"                gpio_write({node['pin']}, {'true' if node['high'] else 'false'})")
        elif kind == "delay":
            lines.append(f"                tasks_sleep({node['ms']})")
        if kind == "input":
            lines += [f"                let level: u64 = gpio_read({node['pin']})",
                      "                if level == 1 {", f"                    pc = {links[ident,'high']}",
                      "                } else {", "                    if level == 0 {",
                      f"                        pc = {links[ident,'low']}", "                    }", "                }"]
        elif kind != "end":
            lines.append(f"                pc = {links[ident,'next']}")
        lines.append("            }")
    lines += ["            budget = budget + 1", "        }"]
    # Each iteration starts and ends with all outputs LOW. Invalid input
    # terminates the current path, rather than choosing an arbitrary branch.
    lines += [f"        gpio_write({pin}, false)" for pin in outputs]
    lines += ["        tasks_sleep(1)", "        cycle = cycle + 1", "    }", "}", ""]
    return "\n".join(lines)


def simulate(model, levels):
    nodes, links, start, inputs, outputs = validate(model)
    if not isinstance(levels, dict) or set(levels) != set(inputs) or any(type(v) is not bool for v in levels.values()):
        raise ValueError("Provide one virtual digital level for each input")
    time = 0
    events = []
    for pin in outputs:
        events.append({"ms": time, "kind": "write", "pin": pin, "high": False})
    for cycle in range(model["cycles"]):
        pc = start
        while pc:
            node = nodes[pc]
            kind = node["kind"]
            events.append({"ms": time, "kind": "node", "id": pc, "cycle": cycle})
            if kind == "end":
                break
            if kind == "input":
                pc = links[pc, "high" if levels[node["pin"]] else "low"]
                continue
            if kind == "write":
                events.append({"ms": time, "kind": "write", "pin": node["pin"], "high": node["high"]})
            elif kind == "delay":
                time += node["ms"]
            pc = links[pc, "next"]
        for pin in outputs:
            events.append({"ms": time, "kind": "write", "pin": pin, "high": False})
        time += 1
    return {"duration_ms": time, "events": events}


def export(destination, name, model):
    return export_source_project(destination, name, source(model), model, "graph.json")


def load(path):
    with Path(path).open("rb") as stream:
        raw = stream.read(65537)
    if len(raw) > 65536:
        raise ValueError("Graph file too large")
    model = json.loads(raw)
    validate(model)
    return model


def example():
    return {"schema":1,"cycles":3,"nodes":[
        {"id":1,"kind":"start","x":40,"y":40},
        {"id":2,"kind":"input","pin":13,"x":240,"y":40},
        {"id":3,"kind":"write","pin":14,"high":True,"x":440,"y":40},
        {"id":4,"kind":"delay","ms":100,"x":640,"y":40},
        {"id":5,"kind":"write","pin":14,"high":False,"x":440,"y":180},
        {"id":6,"kind":"end","x":640,"y":180}],
        "edges":[{"from":1,"port":"next","to":2},{"from":2,"port":"high","to":3},
                 {"from":2,"port":"low","to":5},{"from":3,"port":"next","to":4},
                 {"from":4,"port":"next","to":5},{"from":5,"port":"next","to":6}]}
