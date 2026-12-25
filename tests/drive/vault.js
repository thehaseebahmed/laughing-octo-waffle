// A password manager: it marks what it copies. A press of any key copies.
imports.gi.versions.Gtk = '4.0';
const {Gtk, Gdk, GLib} = imports.gi;
Gtk.init();
const w = new Gtk.Window({title: 'Vault'}), keys = new Gtk.EventControllerKey();
const as = (type, text) => Gdk.ContentProvider.new_for_bytes(type, new GLib.Bytes(new TextEncoder().encode(text)));
keys.connect('key-pressed', () => { w.get_clipboard().set_content(Gdk.ContentProvider.new_union([as('text/plain;charset=utf-8', 'hunter2'), as('x-kde-passwordManagerHint', 'secret')])); return true; });
w.add_controller(keys); w.present();
new GLib.MainLoop(null, false).run();
