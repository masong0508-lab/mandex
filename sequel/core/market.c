#include "market.h"

enum {
    WALK_SPEED = 2, USE_REACH = 15, PUNCH_REACH = 26, WALL_CLEARANCE = 13,
    MAX_CHARGE = GH_MAX_CHARGE, JUMP_BUFFER_TICKS = 6, LEDGE_GRACE_TICKS = 5,
    GALLERY_LEFT = 72, GALLERY_RIGHT = 470
};

enum Interest {
    NONE, EEL_STALL, DUMPLING_STALL, BUTCHER_STALL, BATH_DOOR, MARKET_DOOR,
    TOWEL, BATHER, SHUTTER, BRICKS, LADDER, SLING, VENT, POT,
    WHARF_DOOR, WHARF_EXIT, FOREMAN, GATE_A, GATE_B, WHARF_LADDER,
    TAG_A, TAG_B, SIGNAL
};

static GhState state;
static unsigned previous_buttons;
static int ladder_target, sling_speed, gravity_phase;
static uint32_t visit_seed;
static int visit_index, invitation_slot, invited;

static int clamp(int n, int low, int high)
{
    if (n < low) return low;
    if (n > high) return high;
    return n;
}

static void update_walk_distance(void)
{
    int distance = state.vx < 0 ? -state.vx : state.vx;
    state.walk_distance = distance ? (state.walk_distance + distance) % 40 : 0;
}

static int close_to(int x, int reach)
{
    return state.x >= x - reach && state.x <= x + reach;
}

static void say(const char *line)
{
    state.message = line;
    state.message_ticks = 210;
}

static void update_camera(void)
{
    int width = gh_area_width(state.area);
    state.camera = clamp(state.x - 110, 0, width - GH_WIDTH);
}

static void enter_street(int area, int x)
{
    state.area = area;
    state.x = x;
    state.y = GH_GROUND;
    state.vx = 0;
    state.vy = 0;
    state.mode = GH_WALK;
    state.grounded = 1;
    state.charge = 0;
    state.punch_ticks = 0;
    state.impact_ticks = state.impact_x = state.impact_y = state.impact_face = state.impact_break = 0;
    state.walk_distance = 0;
    state.jump_buffer = state.ledge_grace = 0;
    state.kiss_ticks = 0;
    state.bench_ticks = 0;
    ladder_target = 0;
    sling_speed = 0;
    gravity_phase = 0;
    update_camera();
}

void gh_init(void)
{
    previous_buttons = 0;
    state.frame = 0;
    state.facing = 1;
    state.shutter_hits = 0;
    state.brick_hits = 0;
    state.visits = 0;
    state.won = 0;
    state.bath_complete = 0;
    state.bath_bare = 0;
    state.bench_seen = 0;
    state.wharf_gate_a=state.wharf_gate_b=state.wharf_tags=state.wharf_done=0;
    visit_seed = 0;
    visit_index = 0;
    invited = 0;
    enter_street(GH_MARKET, 32);
    say("Midnight market. Follow your nose.");
}

const GhState *gh_state(void)
{
    return &state;
}

static enum Interest nearby(void)
{
    if (!state.grounded) return NONE;
    if (state.area == GH_WHARF) {
        if (close_to(GH_WHARF_LADDER,USE_REACH)) return WHARF_LADDER;
        if (state.y==GH_ROOF)
            return close_to(GH_TAG_A,USE_REACH)?TAG_A:NONE;
        if (close_to(GH_WHARF_EXIT,USE_REACH)) return WHARF_EXIT;
        if (close_to(GH_FOREMAN,USE_REACH)) return FOREMAN;
        if (close_to(GH_GATE_A,PUNCH_REACH) && state.wharf_gate_a<GH_WALL_HITS) return GATE_A;
        if (close_to(GH_GATE_B,PUNCH_REACH) && state.wharf_gate_b<GH_WALL_HITS) return GATE_B;
        if (close_to(GH_TAG_B,USE_REACH)) return TAG_B;
        if (close_to(GH_SIGNAL,USE_REACH)) return SIGNAL;
        return NONE;
    }
    if (state.area == GH_BATH) {
        if (state.y != GH_GROUND) return NONE;
        if (close_to(GH_BATH_EXIT, USE_REACH)) return MARKET_DOOR;
        if (close_to(GH_TOWEL, USE_REACH)) return TOWEL;
        if (close_to(GH_BATHER, USE_REACH)) return BATHER;
        if (close_to(GH_BRICKS, PUNCH_REACH) && state.brick_hits < GH_WALL_HITS) return BRICKS;
        if (close_to(GH_VENT, USE_REACH)) return VENT;
        return NONE;
    }

    if (close_to(GH_LADDER, USE_REACH)) return LADDER;
    if (state.y == GH_ROOF) {
        if (close_to(GH_SLING, USE_REACH)) return SLING;
        if (close_to(GH_POT, USE_REACH)) return POT;
        return NONE;
    }

    if (close_to(GH_WHARF_DOOR,USE_REACH)) return WHARF_DOOR;
    if (close_to(GH_STALL_A, USE_REACH)) return EEL_STALL;
    if (close_to(GH_STALL_B, USE_REACH)) return DUMPLING_STALL;
    if (close_to(GH_STALL_C, USE_REACH)) return BUTCHER_STALL;
    if (close_to(GH_BATH_DOOR, USE_REACH)) return BATH_DOOR;
    if (close_to(GH_SHUTTER, PUNCH_REACH) && state.shutter_hits < GH_WALL_HITS) return SHUTTER;
    return NONE;
}

const char *gh_prompt(void)
{
    if (state.bench_ticks) return "Move or press USE to leave";
    if (state.kiss_ticks) return "Walk to step away";
    if (state.mode == GH_CHARGE)
        return state.charge == MAX_CHARGE ? "Release USE to fly!" : "Hold USE to pull back";
    if (ladder_target) return state.area==GH_WHARF?"Wharf catwalk ladder":"Kitchen ladder";
    switch (nearby()) {
    case EEL_STALL:      return "USE  Eel seller";
    case DUMPLING_STALL: return "USE  Dumpling stall";
    case BUTCHER_STALL:  return "USE  Butcher";
    case BATH_DOOR:      return "USE  After Hours baths";
    case MARKET_DOOR:    return "USE  Midnight market";
    case TOWEL:          return state.bath_bare ? "USE  Put towel on" : "USE  Hang up towel";
    case BATHER:         return invited ? "Dance in my lap?  USE to join" : "Kiss me?  USE to kiss";
    case SHUTTER:        return "PUNCH  Buckled shutter";
    case BRICKS:         return "PUNCH  Bricked dumbwaiter";
    case LADDER:         return state.y == GH_ROOF ? "USE  Climb down" : "USE  Climb ladder";
    case SLING:          return "Hold USE at the sling";
    case VENT:           return "USE  Ride the steam";
    case POT:            return state.won ? "USE  Taste again" : "USE  Lift the lid";
    case WHARF_DOOR:     return state.won?"USE  Lantern Wharf":"USE  Wharf gate (locked)";
    case WHARF_EXIT:     return "USE  Return to market";
    case FOREMAN:        return "USE  Dock foreman";
    case GATE_A:         return "PUNCH  Jammed freight gate";
    case GATE_B:         return "PUNCH  Rusted flood gate";
    case WHARF_LADDER:   return state.y==GH_ROOF?"USE  Climb down":"USE  Climb catwalk";
    case TAG_A:          return state.wharf_tags&1?"USE  Manifest stamped":"USE  Stamp manifest";
    case TAG_B:          return state.wharf_tags&2?"USE  Cargo seal recovered":"USE  Recover cargo seal";
    case SIGNAL:         return state.wharf_done?"USE  Signal lit":"USE  Signal lantern";
    default:             return "";
    }
}

static void visit_stall(enum Interest stall)
{
    static const char *const first[] = {
        "Like it slippery? Baths past dumplings.",
        "Shutter's stuck, sugar. Give it a fist.",
        "My broth boils across the rooftop gap."
    };
    static const char *const again[] = {
        "Like it slippery, handsome?", "Pinch my dumplings gently.", "Take the bone home, darling."
    };
    int index = stall - EEL_STALL;
    int bit = 1 << index;
    say((state.visits & bit) ? again[index] : first[index]);
    state.visits |= bit;
}

/* Each group of eight eligible entries contains one invitation. The first
   taste seeds the draw, so holding Use or revisiting the bench cannot reroll. */
static void choose_bath_visit(void)
{
    invited = 0;
    if (!state.won || state.bench_seen) return;
    if (visit_index == 0) {
        visit_seed = visit_seed * 1664525u + 1013904223u;
        invitation_slot = (int)(visit_seed >> 29);
    }
    invited = visit_index == invitation_slot;
    visit_index = (visit_index + 1) & 7;
}

static void use(void)
{
    enum Interest object = nearby();
    switch (object) {
    case EEL_STALL:
    case DUMPLING_STALL:
    case BUTCHER_STALL:
        visit_stall(object);
        break;
    case BATH_DOOR:
        enter_street(GH_BATH, GH_BATH_EXIT);
        choose_bath_visit();
        state.facing = 1;
        say("Wet footprints stop under the balcony.");
        break;
    case MARKET_DOOR:
        enter_street(GH_MARKET, GH_BATH_DOOR);
        say("Lantern oil, grill smoke, night air.");
        break;
    case TOWEL:
        state.bath_bare = !state.bath_bare;
        say(state.bath_bare ? "Towel on the hook. Steam on bare skin." : "You wrap the warm towel at your hip.");
        break;
    case BATHER:
        state.facing = 1;
        if (invited) {
            invited = 0;
            state.bench_seen = 1;
            state.bench_ticks = GH_BENCH_TOTAL;
            state.vx = 0;
            state.walk_distance = 0;
            state.punch_ticks = 0;
            say("The market noise fades behind you.");
        } else {
            state.x = GH_BATHER - 10;
            state.kiss_ticks = 72;
            say("You kiss him. Steam and salt on lips.");
        }
        break;
    case LADDER:
        ladder_target = state.y == GH_GROUND ? GH_ROOF : GH_GROUND;
        state.x = GH_LADDER;
        state.grounded = 0;
        state.mode = GH_CLIMB;
        break;
    case SLING:
        state.mode = GH_CHARGE;
        state.x = GH_SLING;
        state.vx = 0;
        state.charge = 1;
        state.facing = 1;
        break;
    case VENT:
        state.mode = GH_STEAM;
        state.grounded = 0;
        state.x = GH_VENT;
        state.facing = 1;
        say("Roast drippings hiss on the boiler.");
        break;
    case WHARF_DOOR:
        if(!state.won){say("Find the rooftop stew first.");break;}
        enter_street(GH_WHARF,GH_WHARF_EXIT);state.facing=1;
        say("Lantern Wharf. Find the missing cargo.");
        break;
    case WHARF_EXIT:
        enter_street(GH_MARKET,GH_WHARF_DOOR);state.facing=-1;
        say("Back under the market lanterns.");
        break;
    case FOREMAN:
        say(state.wharf_done?"The boat is ready. Good work!":"Open both gates. Find both cargo tags.");
        break;
    case WHARF_LADDER:
        ladder_target=state.y==GH_GROUND?GH_ROOF:GH_GROUND;
        state.x=GH_WHARF_LADDER;state.grounded=0;state.mode=GH_CLIMB;
        break;
    case TAG_A:
        say(state.wharf_tags&1?"Manifest already stamped.":"Manifest stamped. One of two tags.");
        state.wharf_tags|=1;break;
    case TAG_B:
        say(state.wharf_tags&2?"Cargo seal already secured.":"Cargo seal recovered. Check the signal.");
        state.wharf_tags|=2;break;
    case SIGNAL:
        if(state.wharf_tags!=3 || state.wharf_gate_a!=GH_WALL_HITS ||
           state.wharf_gate_b!=GH_WALL_HITS){say("Need both cargo tags and both gates.");break;}
        say(state.wharf_done?"The signal is still shining.":"Lantern lit! The night ferry is saved.");
        state.wharf_done=1;break;
    case POT:
        say(state.won ? "Something in the broth licks back." : "You lift the lid. The broth winks.");
        if (!state.won) visit_seed = (uint32_t)(state.frame + 1) * 2654435761u;
        state.won = 1;
        break;
    default:
        break;
    }
}

static void bench_scene(void)
{
    int remaining = --state.bench_ticks;
    state.vx = 0;
    if (remaining < GH_BENCH_CORE && remaining > GH_BENCH_DANCE) {
        state.vx = clamp(GH_BATHER - 10 - state.x, -1, 1);
        state.x += state.vx;
        update_walk_distance();
    } else {
        state.walk_distance = 0;
    }
    switch (remaining) {
    case GH_BENCH_GREETING: say("A long night, isn't it?"); break;
    case GH_BENCH_REPLY: say("Mandex grins. Never a dull moment."); break;
    case GH_BENCH_CORE: say("He gestures toward the bench."); break;
    case GH_BENCH_DANCE: say("You rise, then settle into his lap."); break;
    case GH_BENCH_ROCK:  say("He holds your waist as your hips rock."); break;
    case GH_BENCH_STEAM: say("A towel slips. Steam curls around you."); break;
    case GH_BENCH_KISS:  say("He plants a kiss on your backside."); break;
    case GH_BENCH_PAT:   say("A playful swat. You both laugh."); break;
    case GH_BENCH_STAND: say("His hand steadies you as you rise."); break;
    case GH_BENCH_OUTRO: say("Well, that was an unusual evening."); break;
    case GH_BENCH_RETURN: say("The market is still open. Time to go."); break;
    case 0:              say("Warm tile underfoot. The pipes hum."); break;
    default: break;
    }
}

static int wall_x(void)
{
    if(state.area==GH_WHARF){
        if(state.wharf_gate_a<GH_WALL_HITS)return GH_GATE_A;
        if(state.wharf_gate_b<GH_WALL_HITS)return GH_GATE_B;
        return -1;
    }
    if (state.area == GH_BATH) return state.brick_hits < GH_WALL_HITS ? GH_BRICKS : -1;
    return state.shutter_hits < GH_WALL_HITS ? GH_SHUTTER : -1;
}

static void punch(void)
{
    int wall = wall_x();
    int *hits;
    static const char *const shutters[] = {
        "The shutter bows inward.", "The last rivet squeals.", "The shutter gives. A ladder!"
    };
    static const char *const bricks[] = {
        "Mortar powders your knuckles.", "Hot gravy seeps through the crack.", "Bricks tumble into a dead kitchen."
    };

    static const char *const gates[]={
        "Rust flakes from the hinge.","The warped braces buckle.","The freight passage opens."
    };
    state.punch_ticks = 12;
    if (wall < 0 || state.y <= GH_ROOF || !close_to(wall, PUNCH_REACH)) return;
    if ((wall - state.x) * state.facing <= 0) return;
    if(state.area==GH_WHARF){
        hits=wall==GH_GATE_A?&state.wharf_gate_a:&state.wharf_gate_b;
        say(gates[*hits]);
    }else{
        hits=state.area==GH_BATH?&state.brick_hits:&state.shutter_hits;
        say(state.area==GH_BATH?bricks[*hits]:shutters[*hits]);
    }
    ++*hits;
    state.impact_ticks=GH_IMPACT_TICKS;
    state.impact_x=wall;
    state.impact_y=clamp(state.y-22,GH_ROOF+4,GH_GROUND-5);
    state.impact_face=state.facing;
    state.impact_break=*hits==GH_WALL_HITS;
}

static int on_roof(void)
{
    if(state.area==GH_WHARF)return state.x>=GH_CATWALK_LEFT && state.x<=GH_CATWALK_RIGHT;
    if (state.area == GH_BATH) return state.x >= GALLERY_LEFT && state.x <= GALLERY_RIGHT;
    return gh_market_roof_at(state.x);
}

static void horizontal(int velocity)
{
    int wall = wall_x();
    int width = gh_area_width(state.area);
    int next = clamp(state.x + velocity, 8, width - 9);
    if (wall >= 0 && state.y > GH_ROOF) {
        if (state.x < wall && next > wall - WALL_CLEARANCE) next = wall - WALL_CLEARANCE;
        if (state.x > wall && next < wall + WALL_CLEARANCE) next = wall + WALL_CLEARANCE;
    }
    state.vx = next - state.x;
    state.x = next;
}

static void touch_down(int y)
{
    state.y = y;
    state.grounded = 1;
    state.mode = GH_WALK;
    state.vy = 0;
    state.vx = 0;
    gravity_phase = 0;
    sling_speed = 0;
    state.ledge_grace = 0;
}

static void ride(void)
{
    if (ladder_target) {
        int remaining = ladder_target - state.y;
        state.vx = 0;
        state.vy = clamp(remaining, -2, 2);
        state.y += state.vy;
        if (state.y == ladder_target) {
            touch_down(ladder_target);
            ladder_target = 0;
        }
        return;
    }

    state.vx = clamp(GH_BALCONY - state.x, 0, 2);
    state.vy = clamp(GH_ROOF - state.y, -2, 0);
    state.x += state.vx;
    state.y += state.vy;
    if (state.x == GH_BALCONY && state.y == GH_ROOF) {
        touch_down(GH_ROOF);
        state.bath_complete = 1;
        say("Over the tiles. Left to the market.");
    }
}

static void move_actor(int direction, int jump)
{
    int old_y = state.y;
    horizontal(sling_speed ? sling_speed + direction : direction * WALK_SPEED);
    if (jump && !sling_speed) state.jump_buffer = JUMP_BUFFER_TICKS;
    /* A fresh press shortly before landing survives until the next grounded
       tick; a short roof-edge grace window allows one late takeoff. */
    if (state.jump_buffer && (state.grounded || state.ledge_grace) && !sling_speed) {
        state.jump_buffer = state.ledge_grace = 0;
        state.vy = -6;
        state.walk_distance = 0;
        state.mode = GH_AIR;
        state.grounded = 0;
        gravity_phase = 0;
    } else if (state.grounded) {
        if (state.y != GH_ROOF || on_roof()) {
            state.ledge_grace = 0;
            state.jump_buffer = 0;
            update_walk_distance();
            return;
        }
        state.walk_distance = 0;
        state.mode = GH_AIR;
        state.grounded = 0;
        state.ledge_grace = LEDGE_GRACE_TICKS;
        gravity_phase = 0;
    }
    if (state.jump_buffer > 0) --state.jump_buffer;
    if (state.ledge_grace > 0) --state.ledge_grace;
    state.y += state.vy;
    gh_gravity_tick(&state.vy,&gravity_phase);
    if (state.vy < 0) return;
    if (old_y <= GH_ROOF && state.y >= GH_ROOF && on_roof()) {
        touch_down(GH_ROOF);
    } else if (state.y >= GH_GROUND) {
        if (sling_speed) say("Short of the roof. Try a deeper pull.");
        touch_down(GH_GROUND);
    }
}

void gh_step(unsigned buttons)
{
    unsigned pressed = buttons & ~previous_buttons;
    int direction = !!(buttons & GH_RIGHT) - !!(buttons & GH_LEFT);
    int was_charging = state.mode == GH_CHARGE;
    previous_buttons = buttons;
    if (pressed & GH_RESTART) {
        gh_init();
        previous_buttons = buttons;
        return;
    }

    state.frame = (state.frame + 1) & 0x7fff;
    if (state.message_ticks > 0 && --state.message_ticks == 0) state.message = "";
    if (state.punch_ticks > 0) --state.punch_ticks;
    if (state.impact_ticks > 0) --state.impact_ticks;
    if (state.bench_ticks) {
        if (!(pressed & (GH_LEFT | GH_RIGHT | GH_USE | GH_PUNCH | GH_JUMP))) {
            bench_scene();
            update_camera();
            return;
        }
        state.bench_ticks = 0;
        state.walk_distance = 0;
        state.jump_buffer = state.ledge_grace = 0;
        state.vx = state.vy = state.punch_ticks = 0;
        /* A fresh movement direction resumes walking immediately; an action
           used to dismiss the scene must not punch, jump, or accept again. */
        pressed &= ~(GH_USE | GH_PUNCH | GH_JUMP);
        say("You stand and stretch your legs.");
    }
    if (state.kiss_ticks > 0) {
        if (direction || (pressed & (GH_PUNCH | GH_JUMP))) state.kiss_ticks = 0;
        else --state.kiss_ticks;
    }
    if (!ladder_target && state.mode != GH_STEAM && !was_charging) {
        if (direction) state.facing = direction;
        if (pressed & GH_PUNCH) punch();
        if ((pressed & GH_USE) && !state.kiss_ticks) use();
    }

    if (ladder_target || state.mode == GH_STEAM) {
        state.jump_buffer = state.ledge_grace = 0;
        ride();
    } else if (state.mode == GH_CHARGE) {
        state.jump_buffer = state.ledge_grace = 0;
        if (buttons & GH_USE) {
            if (was_charging && state.charge < MAX_CHARGE) ++state.charge;
        } else {
            sling_speed = gh_launch_speed(state.charge);
            state.vy = -sling_speed;
            state.charge = 0;
            state.grounded = 0;
            state.mode = GH_AIR;
            gravity_phase = 0;
            move_actor(direction, 0);
        }
    } else if (!state.bench_ticks) {
        move_actor(direction, pressed & GH_JUMP);
    }
    update_camera();
}
