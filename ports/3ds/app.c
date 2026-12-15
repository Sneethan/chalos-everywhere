#include "app.h"
#include <string.h>

static const size_t packs[] = {1, 3, 6, 13};
static const char *const categories[] = {
    "Empanadas", "Breakfast burrito", "Chicken sandwich", "Coffee", "Review cart"
};
static const char *const pack_names[] = {"1 empanada", "3 empanadas", "6 empanadas", "13 empanadas"};

/* Translate filtered display rows back to stable indices in the original menu. */
size_t app_modifier(const App *a, size_t row)
{
    const ch_menu *m = a->cart.menu;
    if (a->screen == BURRITO_MOD)
        return row < m->burrito_mods.count ? row : CH_OPTIONS;
    for (size_t i = 0; i < m->sandwich_mods.count; ++i) {
        if (!ch_sandwich_modifier(m, a->draft.choice, i)) continue;
        if (row == 0) return i;
        --row;
    }
    return CH_OPTIONS;
}

bool app_checked(const App *a, size_t row)
{
    size_t index = app_modifier(a, row);
    for (size_t i = 0; i < a->draft.mod_count; ++i)
        if (a->draft.mods[i] == index) return true;
    return false;
}

size_t app_rows(const App *a)
{
    const ch_menu *m = a->cart.menu;
    switch (a->screen) {
    case LOCATION: return a->config.count;
    case MENU: return a->shelf_count;
    case PACK: return 4;
    case FLAVOR: return m->flavors.count;
    case TYPE: return m->types.count;
    case SALSA: return m->salsas.count;
    case VERSION: return m->sandwiches.count;
    case SIZE: return m->coffees.count;
    case BURRITO_MOD: case SANDWICH_MOD: {
        size_t n = 0;
        while (app_modifier(a, n) != CH_OPTIONS) ++n;
        return n + 1;
    }
    case CART: return a->cart.count + 1;
    case RESET: case CONFIRM: return 2;
    case SUBMIT: case QR: return 0;
    }
    return 0;
}

const char *app_label(const App *a, size_t row)
{
    const ch_menu *m = a->cart.menu;
    switch (a->screen) {
    case LOCATION: return a->config.locations[row].name;
    case MENU: return categories[a->shelf[row]];
    case PACK: return pack_names[row];
    case FLAVOR: return m->flavors.values[row];
    case TYPE: return m->types.values[row];
    case SALSA: return m->salsas.values[row];
    case VERSION: return m->sandwiches.values[row];
    case SIZE: return m->coffees.values[row];
    case BURRITO_MOD: case SANDWICH_MOD: {
        size_t index = app_modifier(a, row);
        if (index == CH_OPTIONS) return "Add to cart";
        return a->screen == BURRITO_MOD ? m->burrito_mods.values[index] :
                                          m->sandwich_mods.values[index];
    }
    case CART:
        return row < a->cart.count ? categories[a->cart.items[row].kind] :
               (row ? (a->link[0] ? "Show existing Square QR" : "Square checkout") : "Cart empty - browse menu");
    case RESET: return row ? "Clear cart and change location" : "Keep cart";
    case CONFIRM: return row ? "Create payment link" : "Return to cart";
    case SUBMIT: case QR: return "";
    }
    return "";
}

static void go(App *a, Screen screen, size_t cursor)
{
    a->screen = screen;
    a->cursor = cursor;
    a->notice = NULL;
}

static void browse(App *a) { go(a, MENU, a->category); }

static void add(App *a)
{
    if (ch_cart_add(&a->cart, &a->draft)) {
        a->link[0] = 0;
        browse(a);
        a->notice = "Added to cart";
    } else {
        browse(a);
        a->notice = "Could not add item";
    }
}

static void change(App *a)
{
    if (a->cart.count) go(a, RESET, 0);
    else {
        a->link[0] = 0;
        memset(&a->cart, 0, sizeof a->cart);
        go(a, LOCATION, 0);
    }
}

static void back(App *a)
{
    switch (a->screen) {
    case LOCATION: break;
    case MENU: change(a); break;
    case FLAVOR:
        if (a->picked) {
            a->cursor = a->history[--a->picked];
            --a->draft.counts[a->cursor];
        } else go(a, PACK, 0);
        break;
    case SALSA: go(a, TYPE, a->draft.choice); break;
    case BURRITO_MOD: go(a, SALSA, a->draft.salsa); break;
    case SANDWICH_MOD:
        a->draft.mod_count = 0;
        go(a, VERSION, a->draft.choice);
        break;
    case CONFIRM: case QR:
        go(a, CART, a->cart.count);
        break;
    default: browse(a);
    }
}

static void toggle(App *a, size_t index)
{
    ch_item *d = &a->draft;
    if (index == CH_OPTIONS) { add(a); return; }
    for (size_t i = 0; i < d->mod_count; ++i) {
        if (d->mods[i] != index) continue;
        --d->mod_count;
        memmove(&d->mods[i], &d->mods[i+1], (d->mod_count-i)*sizeof *d->mods);
        return;
    }
    if (d->mod_count < CH_OPTIONS) d->mods[d->mod_count++] = index;
}

void app_checkout_done(App *a, bool success)
{
    if (a->screen != SUBMIT) return;
    a->body[0] = 0;
    if (success && a->link[0]) go(a, QR, 0);
    else {
        a->link[0] = 0;
        go(a, CART, a->cart.count);
    }
}

void app_action(App *a, Action action)
{
    if (a->screen == SUBMIT) return;
    size_t n = app_rows(a), i = a->cursor;
    a->notice = NULL;
    if (action == BACK) { back(a); return; }
    if (action == CHANGE && (a->screen == MENU || a->screen == CART)) {
        change(a);
        return;
    }
    if (action == VIEW_CART && a->screen == MENU) { go(a, CART, 0); return; }
    if (action == REMOVE && a->screen == CART && ch_cart_remove(&a->cart, i)) {
        a->link[0] = 0;
        a->notice = "Removed from cart";
        return;
    }
    if (!n) return;
    if (action == UP) a->cursor = (i+n-1)%n;
    if (action == DOWN) a->cursor = (i+1)%n;
    if (action != ACCEPT) return;
    switch (a->screen) {
    case LOCATION:
        a->cart.location = &a->config.locations[i];
        a->cart.menu = &a->menu;
        /* Rows are transient. Only the kind identifies a category and its cart lines. */
        a->shelf_count = 0;
        if (a->menu.flavors.count) a->shelf[a->shelf_count++] = CH_EMPANADAS;
        if (a->menu.types.count && a->menu.salsas.count) a->shelf[a->shelf_count++] = CH_BURRITO;
        if (a->menu.sandwiches.count) a->shelf[a->shelf_count++] = CH_SANDWICH;
        if (a->menu.coffees.count) a->shelf[a->shelf_count++] = CH_COFFEE;
        if (!a->shelf_count) { change(a); a->notice = "No live items available"; break; }
        a->category = 0;
        browse(a);
        break;
    case MENU: {
        static const Screen flows[] = {PACK, TYPE, VERSION, SIZE};
        if (a->cart.count >= CH_ITEMS) { a->notice = "Cart full - remove an item"; break; }
        a->category = i;
        memset(&a->draft, 0, sizeof a->draft);
        a->draft.kind = a->shelf[i];
        go(a, flows[a->draft.kind], 0);
        break;
    }
    case PACK: a->pack = packs[i]; a->picked = 0; go(a, FLAVOR, 0); break;
    case FLAVOR:
        a->history[a->picked++] = i;
        ++a->draft.counts[i];
        if (a->picked == a->pack) add(a);
        break;
    case TYPE: a->draft.choice = i; go(a, SALSA, 0); break;
    case SALSA: a->draft.salsa = i; go(a, BURRITO_MOD, 0); break;
    case VERSION: a->draft.choice = i; go(a, SANDWICH_MOD, 0); break;
    case SIZE: a->draft.choice = i; add(a); break;
    case SANDWICH_MOD: case BURRITO_MOD: toggle(a, app_modifier(a, i)); break;
    case RESET:
        if (i) { a->cart.count = 0; change(a); }
        else browse(a);
        break;
    case CART:
        if (!a->cart.count) browse(a);
        else if (i < a->cart.count) a->cursor = a->cart.count;
        else if (a->link[0]) go(a, QR, 0);
        else go(a, CONFIRM, 0);
        break;
    case CONFIRM:
        if (!i) back(a);
        else if (ch_checkout_request(&a->cart, a->body, sizeof a->body))
            go(a, SUBMIT, 0);
        else a->notice = "Cannot prepare cart";
        break;
    case SUBMIT: case QR: break;
    }
}
