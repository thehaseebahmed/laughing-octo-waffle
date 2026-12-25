// Copies on X11 in ways that xclip cannot. Runs until something else is copied.
// usage: copy secret TEXT   as a password manager does, with a mark that nobody should keep it
//        copy parts TEXT    as an app does with a long text, in several parts
#include <stdlib.h>
#include <string.h>
#include <xcb/xcb.h>

static xcb_connection_t *conn;

static xcb_atom_t atom(const char *name) {
    xcb_intern_atom_reply_t *r = xcb_intern_atom_reply(conn, xcb_intern_atom(conn, 0, (uint16_t)strlen(name), name), NULL);
    xcb_atom_t a = r->atom;
    free(r);
    return a;
}

static void put(xcb_window_t to, xcb_atom_t where, xcb_atom_t type, const void *bytes, size_t length) {
    xcb_change_property(conn, XCB_PROP_MODE_REPLACE, to, where, type, 8, (uint32_t)length, bytes);
}

int main(int count, char **args) {
    if (count != 3) return 2;
    bool secret = !strcmp(args[1], "secret");
    const char *text = args[2];
    conn = xcb_connect(NULL, NULL);
    if (xcb_connection_has_error(conn)) return 1;
    xcb_atom_t clipboard = atom("CLIPBOARD"), utf8 = atom("UTF8_STRING"), hint = atom("x-kde-passwordManagerHint"), incr = atom("INCR");
    xcb_atom_t forms[3] = { atom("TARGETS"), utf8, hint };
    xcb_window_t own = xcb_generate_id(conn), root = xcb_setup_roots_iterator(xcb_get_setup(conn)).data->root;
    xcb_create_window(conn, XCB_COPY_FROM_PARENT, own, root, 0, 0, 1, 1, 0, XCB_WINDOW_CLASS_INPUT_OUTPUT, XCB_COPY_FROM_PARENT, 0, NULL);
    xcb_set_selection_owner(conn, own, clipboard, XCB_CURRENT_TIME);
    xcb_flush(conn);
    // Which part of the text goes next, and to whom.
    size_t sent = 0;
    xcb_window_t to = 0;
    xcb_atom_t place = 0;
    for (xcb_generic_event_t *e; (e = xcb_wait_for_event(conn)); free(e)) {
        switch (e->response_type & 0x7f) {
        case XCB_SELECTION_CLEAR: return 0;
        case XCB_PROPERTY_NOTIFY: {
            xcb_property_notify_event_t *p = (xcb_property_notify_event_t *)e;
            if (!to || p->window != to || p->atom != place || p->state != XCB_PROPERTY_DELETE) break;
            size_t part = strlen(text) - sent < 5 ? strlen(text) - sent : 5;
            put(to, place, utf8, text + sent, part);
            sent += part;
            if (!part) to = 0;
            break;
        }
        case XCB_SELECTION_REQUEST: {
            xcb_selection_request_event_t *r = (xcb_selection_request_event_t *)e;
            xcb_selection_notify_event_t answer = { .response_type = XCB_SELECTION_NOTIFY, .time = r->time, .requestor = r->requestor, .selection = r->selection, .target = r->target, .property = r->property };
            if (r->target == forms[0]) {
                xcb_change_property(conn, XCB_PROP_MODE_REPLACE, r->requestor, r->property, XCB_ATOM_ATOM, 32, secret ? 3 : 2, forms);
            } else if (r->target == hint && secret) {
                put(r->requestor, r->property, hint, "secret", 6);
            } else if (r->target == utf8 && secret) {
                put(r->requestor, r->property, utf8, text, strlen(text));
            } else if (r->target == utf8) {
                const uint32_t deletes = XCB_EVENT_MASK_PROPERTY_CHANGE, size = (uint32_t)strlen(text);
                xcb_change_window_attributes(conn, r->requestor, XCB_CW_EVENT_MASK, &deletes);
                xcb_change_property(conn, XCB_PROP_MODE_REPLACE, r->requestor, r->property, incr, 32, 1, &size);
                sent = 0;
                to = r->requestor;
                place = r->property;
            } else {
                answer.property = XCB_ATOM_NONE;
            }
            xcb_send_event(conn, 0, r->requestor, 0, (const char *)&answer);
        }
        }
        xcb_flush(conn);
    }
    return 0;
}
