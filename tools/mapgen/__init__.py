"""A procedural Hearts of Iron IV map generator: one new world, written as a map mod.

Entry points: tools/make_random_map.py (command line) and tools/mapgen_ui.py (the browser interface).
Everything is driven by one settings dict (config.DEFAULTS); the same settings and seed give the same map.
The generated files are game-derived data: never commit them.
"""
