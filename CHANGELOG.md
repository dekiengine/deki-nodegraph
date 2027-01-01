# Changelog

Notable changes to `deki-nodegraph`. Engine and editor changes are in the
[engine changelog](https://github.com/dekiengine/deki-engine/blob/master/CHANGELOG.md).

A package's `minEngine` names the engine version it needs. Before 1.0 a
breaking change bumps the minor across the editor, the engine and every
package together, so a package with no changes of its own is still released
alongside one that has them.

## Unreleased

### Added
- **A node graph can be edited on a device.** `NodeGraphDraft` is a graph being
  edited without the editor's libraries: it reads and writes the compiled
  graph, and adds, copies, links and removes nodes. `INodeGraphHost` is how such
  an editor finds what runs a graph and hands it the changed one. The node
  types' descriptions (`NodeTypeRegistry`) are there in a build that asks for
  descriptions (`DEKI_HAS_DESCRIPTIONS`), no longer only in the editor.

### Fixed
- A build ships what a graph uses, such as an animation an action plays. An
  asset named only in a graph was left out, and on a device it did nothing.

### Changed
- Code moved off C idioms, with no change in behaviour: `()` in place of
  `(void)` in parameter lists, `a != b` in place of `!(a == b)`.

## 0.60.0

### Changed
- Code moved off C idioms, with no change in behaviour: `()` in place of
  `(void)` in parameter lists, `a != b` in place of `!(a == b)`.

## 0.40.0

### Changed
- `minEngine` 0.40.0: built against engine 0.40.0. A build of this package
  from before does not load and is rebuilt.

## 0.22.0

### Changed
- `minEngine` 0.22.0: built against engine 0.22.0. A build of this package
  from before does not load and is rebuilt.

## 0.19.0

### Changed
- `minEngine` 0.19.0: built against engine 0.19.0, whose component metadata records the package each class is in. A build of this package from before does not load and is rebuilt.

### Added
- `DekiNodeMeta::package`: the package a node type is in. The node graph window
  shows each node's names with that package's translations first. The
  reflection codegen of the next engine release writes this field, so that
  engine needs this version of deki-nodegraph and the other way round:
  release them together.
- Japanese, Simplified Chinese and Korean: `editor/lang/ja.json`, `zh.json`
  and `ko.json` translate the names, tooltips and enum values this
  package's components show in the Inspector.
- The package's editor text goes through the editor's translation (`Tr`), so
  it shows in the editor's language. Needs the editor release that adds
  `Localization.h`; raise `minEngine` to it when releasing.

## 0.18.0

### Changed
- `minEngine` 0.18.0. Reflection ABI 21: the package must be rebuilt.
- **Names follow the code style** (deki-engine/docs/codestyle): types, functions and enum values are PascalCase, constants kPascalCase, members m_PascalCase, locals and parameters camelCase. The code is formatted with clang-format 22.
- The functions the editor finds by name are PascalCase: DekiNodeGraphRegisterComponents, DekiNodeGraphGetAutoComponentCount, DekiNodeGraphEnsureRegistered and the rest. Built against engine ABI 21; a build of this package from before does not load and is rebuilt.
- Renamed: a node's `StaticNodeDisplayName` is `kStaticNodeDisplayName`.

## 0.17.0

### Added
- **Graphs can be authored from the command line** (`--tool` / `--script` /
  MCP), through the same document model and validation as the Node Graph
  window: `graph_add_node` (optionally choosing the node's id and its seeded
  entry's id, so a script can wire what it has just added), `graph_connect`
  (pins by index or label, a state's transitions included), `graph_set_values`,
  `graph_add_child` (e.g. a variable), `graph_get`. Enum fields take their
  names. The canvas rules the window's menus enforce are enforced here.
- `graph_view`: point the open Node Graph window at a canvas and select a
  node - for a screenshot, or to show someone where to look.

### Changed
- `minEngine` 0.17.0. Reflection ABI 20: the package must be rebuilt.

## 0.16.0

### Changed
- **Moved into the `DekiNodeGraph` namespace.** Every component was declared at global
  scope, which made its identity a bare class name — the name a scene file
  stores and the name the registry keys on — so two packages defining one name
  collided there with nothing to tell them apart. Each component carries
  `DEKI_FORMER_NAME` with the name it was saved under before, so existing
  scenes load unchanged and are written back qualified on the next save.
  Code naming these types needs the namespace: `using namespace DekiNodeGraph;` or a
  qualified name.
- Enum properties are stored by name rather than by number, so appending to an
  enum or reordering one no longer changes what a saved scene means. Files
  written before this still read.
- `minEngine` 0.16.0. Reflection ABI 17: the package must be rebuilt.

## 0.15.0

### Added
- Unit tests for the graph queries an interpreter walks (`FindNode`,
  `FindFirstOfType`, `Next`) including dangling links, self-links and several
  links on one output pin, and for the compiled-blob loader refusing truncated
  and malformed input rather than reading past the end of it.
