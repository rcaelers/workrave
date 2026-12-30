// Run with: node ui/applets/gnome-shell-45/test/prelude.test.cjs
const assert = require("assert").strict;
const { readFileSync } = require("fs");
const vm = require("vm");

// Load the actual actors and D-Bus methods without GJS. Node 12 doesn't
// support the static blocks used to register the actors with GObject.
function source(name) {
  return readFileSync(`${__dirname}/../src/${name}.js`, "utf8")
    .replace(/^import .*;$/gm, "")
    .replace(/^export /gm, "")
    .replace(/static \{\s*GObject.registerClass\(.*\);\s*\}/g, "");
}

class Widget {
  constructor(...args) {
    this.handlers = {};
    this._init(...args);
  }
  _init(props) { Object.assign(this, props); }
  connect(name, callback) { this.handlers[name] = callback; }
  destroy() { this.handlers.destroy(); }
  set_style(style) { this.style = style; }
  get_clutter_text() { return this; }
  set_text(text) { this.text = text; }
  set_use_markup() {}
  add_style_class_name() {}
  add_child(child) { if (!this.child) this.child = child; }
  get_first_child() { return this.child; }
  get_theme_node() { return { get_content_box: (box) => box }; }
  set_allocation() {}
  allocate() {}
  set_position(x, y) { this.position = [x, y]; }
  set_track_hover() {}
  show() {}
  hide() {}
  queue_relayout() {}
  queue_repaint() {}
  queue_redraw() {}
  sync_hover() {}
}

function testPrelude(version, sanctuary) {
  const monitors = [
    { x: 1920, y: 0, width: 3840, height: 1620 },
    { x: 0, y: 0, width: 1920, height: 1080 },
  ];
  const actors = new Set();
  const timers = new Set();
  const boxes = [];
  class BoxLayout extends Widget {
    _init(props) {
      if (version >= 51) assert(!("vertical" in props), "vertical was removed");
      super._init(props);
      const infoClass = sanctuary ? "sanctuary-prelude-info" : "prelude-info";
      if (props.style_class === infoClass) boxes.push(this);
    }
  }
  if (version >= 48) {
    BoxLayout.prototype.set_orientation = function (value) {
      this.orientation = value;
    };
  }

  class Timebar {
    set_progress(value, max, color) { this.progress = [value, max, color]; }
    set_secondary_progress() {}
    set_text() {}
    set_text_alignment() {}
  }

  const Manager = vm.runInNewContext(
    `${source("prelude_window")}
     const Prelude = { PreludeWindow };
     ${source("prelude_manager")}
     PreludeManager`,
    {
      _: (text) => text,
      GObject: { registerClass: (cls) => cls },
      Clutter: { Constraint: class {}, ActorAlign: {}, Orientation: { VERTICAL: 1 } },
      St: { Widget, BoxLayout, Icon: Widget, Label: Widget, DrawingArea: Widget },
      Workrave: { Timebar, ColorId: { ACTIVE: 0, OVERDUE: 2 } },
      Gio: { FileIcon: class {}, File: { new_for_path: (path) => path } },
      GLib: {
        timeout_add(priority, delay, callback) {
          assert.equal(delay, 500);
          timers.add(callback);
          return callback;
        },
        source_remove: (id) => timers.delete(id),
      },
      Main: {
        layoutManager: { monitors },
        uiGroup: {
          add_child: (actor) => actors.add(actor),
          remove_child: (actor) => actors.delete(actor),
        },
      },
    },
  );

  const manager = new Manager();
  manager.Init("normal", "sad", "orange", "red");
  manager.SetSanctuary(sanctuary);
  manager.Start("Rest break");
  assert.deepEqual([...actors].map((actor) => actor._monitor), monitors);
  const positions = () => [...actors].map((actor) => {
    actor.vfunc_allocate({ x1: 0, y1: 0, x2: 300, y2: 100 });
    return actor.position;
  });
  assert.deepEqual(positions(), [[3690, 760], [810, 490]]);
  assert.equal(boxes.length, monitors.length);
  for (const box of boxes) {
    if (version >= 48) assert.equal(box.orientation, 1);
    else assert.equal(box.vertical, true);
  }
  manager.SetStage("move_out");
  assert.deepEqual(positions(), [[3690, 20], [810, 20]]);
  manager.SetProgress(16, 30);
  manager.SetProgressText("Break in 0:14");
  manager.Refresh();
  manager.SetStage("warn");
  assert.equal(timers.size, 2);
  for (const tick of timers) tick();
  for (const actor of actors) {
    assert.equal(actor.avoid(100), actor._monitor.y + 20);
    if (sanctuary) {
      assert.equal(actor._timebar._fraction, 14 / 30);
      assert.equal(actor._countdown_label.text, "Break in 0:14");
    } else {
      assert.deepEqual(actor._timebar._timebar.progress, [16, 30, 2]);
    }
    assert.match(actor._frame.style, /orange/);
  }
  manager.Stop();
  manager.Terminate();
  assert.equal(actors.size, 0);
  assert.equal(timers.size, 0);
  const style = sanctuary ? "Sanctuary" : "Classic";
  console.log(`ok - two-monitor ${style} prelude on simulated GNOME Shell ${version}`);
}

for (const version of [51, 48, 45]) {
  testPrelude(version, false);
  testPrelude(version, true);
}
