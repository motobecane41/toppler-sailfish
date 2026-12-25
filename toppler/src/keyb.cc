/* Tower Toppler - Nebulus
 * Copyright (C) 2000-2012  Andreas R�ver
 *
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public License
 * as published by the Free Software Foundation; either version 2
 * of the License, or (at your option) any later version.

 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.

 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software
 * Foundation, Inc., 59 Temple Place - Suite 330, Boston, MA  02111-1307, USA.
 */

#include "keyb.h"

#include "decl.h"
#include "screen.h"

#include <SDL.h>

static ttkey keydown, keytyped;
static char chartyped;
static SDL_Keycode sdlkeytyped;
static Uint16 mouse_x, mouse_y;
static bool mouse_moved;
static Uint16 mouse_button;
static int joy_inited = 0;
static SDL_Joystick *joy;

/* --- Sailfish OS on-screen touch controls ------------------------------
 * Visible buttons, drawn by screen.cc over the game image: a d-pad in
 * the lower left, fire in the lower right, pause in the upper right.
 * Slide between directions. Fire and pause stay captured until release.
 * Keyboard and gamepad input are unchanged.
 */

#include "arcade.h"
static ArcadeTouches touches;
static int tcount[ttbtn_count];  /* fingers/mouse holding each button */
static bool touchfinger_seen;  /* any SDL_FINGER* event seen so far */

static ttkey touch_bit(int btn)
{
  switch (btn) {
  case ttbtn_up:    return up_key;
  case ttbtn_down:  return down_key;
  case ttbtn_left:  return left_key;
  case ttbtn_right: return right_key;
  case ttbtn_fire:  return fire_key;
  case ttbtn_pause: return pause_key;
  default:          return no_key;
  }
}

/* SDL_Keycode for a button: the menu system works on SDL_Keycode
 * (key_sdlkey/key_sdlkey2conv), so touch has to set sdlkeytyped as
 * well. SDLK_RETURN (not SPACE) for fire: key_sdlkey2conv maps both to
 * fire_key, and the name-entry box only accepts SDLK_RETURN. */
static SDL_Keycode touch_sdlkey(int btn)
{
  switch (btn) {
  case ttbtn_up:    return SDLK_UP;
  case ttbtn_down:  return SDLK_DOWN;
  case ttbtn_left:  return SDLK_LEFT;
  case ttbtn_right: return SDLK_RIGHT;
  case ttbtn_fire:  return SDLK_RETURN;
  case ttbtn_pause: return SDLK_p;
  default:          return SDLK_UNKNOWN;
  }
}

static void touch_press(int btn)
{
  if (btn < 0 || btn >= ttbtn_count)
    return;
  if (tcount[btn]++ == 0) {
    keydown = (ttkey)(keydown | touch_bit(btn));
    keytyped = (ttkey)(keytyped | touch_bit(btn));
    sdlkeytyped = touch_sdlkey(btn);
  }
}

static void touch_release(int btn)
{
  if (btn < 0 || btn >= ttbtn_count || tcount[btn] == 0)
    return;
  if (--tcount[btn] == 0)
    keydown = (ttkey)(keydown & ~touch_bit(btn));
}

/* SDL_RenderSetLogicalSize maps mouse and normalized finger events
 * to the same logical canvas used for drawing, including letterboxing. */
static void touch_layout(ttouchbtn *btns)
{
  /* Smaller discs: the previous sizes covered too much of the game
   * image. The hit test uses r * 3 / 2, so the radius also sets the
   * touch target size. Pause keeps its absolute size. */
  const int r = SCREENHEI / 9;
  const int d = r * 3 / 2;
  const int cx = d + r + 30, cy = SCREENHEI - cx;
  auto place = [btns](int kind, int x, int y, int radius) {
    btns[kind].kind = kind;
    btns[kind].cx = x;
    btns[kind].cy = y;
    btns[kind].r = radius;
  };
  place(ttbtn_up, cx, cy - d, r);
  place(ttbtn_down, cx, cy + d, r);
  place(ttbtn_left, cx - d, cy, r);
  place(ttbtn_right, cx + d, cy, r);
  place(ttbtn_fire, SCREENWID - 108, cy, r * 3 / 2);
  place(ttbtn_pause, SCREENWID - 64, 64, SCREENHEI * 3 / 28);
}


static int touch_hit(int x, int y)
{
  static const int scale = arcade_option("ARCADE_TARGET", 150, 100, 175);
  ttouchbtn btns[ttbtn_count];
  ArcadeButton targets[ttbtn_count];
  touch_layout(btns);
  for (int i = 0; i < ttbtn_count; ++i)
    targets[i] = {btns[i].cx, btns[i].cy, btns[i].r, btns[i].kind};
  int index = arcade_hit(targets, ttbtn_count, x, y, scale);
  return index < 0 ? -1 : targets[index].action;
}



static void touch_finger_down(SDL_FingerID fid, int x, int y)
{
  ArcadeFinger *f = arcade_down(&touches, fid, x, y, SDL_GetTicks());
  if (!f) return;
  f->role = touch_hit(x, y);
  if (f->role >= 0) touch_press(f->role);
}

static void touch_finger_move(SDL_FingerID fid, int x, int y)
{
  ArcadeFinger *f = arcade_move(&touches, fid, x, y);
  if (!f || f->role == ttbtn_fire || f->role == ttbtn_pause) return;
  int btn = touch_hit(x, y);
  if (btn == ttbtn_fire || btn == ttbtn_pause) btn = -1;
  if (btn != f->role) {
    touch_release(f->role);
    f->role = btn;
    if (btn >= 0) touch_press(btn);
  }
}

static void touch_finger_up(SDL_FingerID fid)
{
  int btn = arcade_up(&touches, fid);
  if (btn >= 0) touch_release(btn);
}

void key_touch_buttons(int *count, ttouchbtn *btns)
{

  touch_layout(btns);
  *count = ttbtn_count;

  for (int i = 0; i < ttbtn_count; i++)
    btns[i].pressed = (tcount[btns[i].kind] > 0);
}

class quit_action_class {};

#define JOYSTICK_DEADZONE 6000

bool tt_has_focus;

struct _ttkeyconv {
   ttkey outval;
   SDL_Keycode key;
} static ttkeyconv[] = {
   {up_key, SDLK_UP},
   {down_key, SDLK_DOWN},
   {left_key, SDLK_LEFT},
   {right_key, SDLK_RIGHT},
   {fire_key, SDLK_SPACE},
   {fire_key, SDLK_RETURN},
   {break_key, SDLK_ESCAPE},
   {pause_key, SDLK_p},
   {up_key, SDLK_UP},
   {down_key, SDLK_DOWN},
   {left_key, SDLK_LEFT},
   {right_key, SDLK_RIGHT},
   {fire_key, SDLK_SPACE},
   {break_key, SDLK_ESCAPE},
   {pause_key, SDLK_p},
};

void key_redefine(ttkey code, SDL_Keycode key) {
  int i;

  for (i = SIZE(ttkeyconv) - 1; i >= 0; i--)
    if (ttkeyconv[i].outval == code) {
      ttkeyconv[i].key = key;
      break;
    }
}

void key_init(void) {
  /* Sailfish port: keep SDL's synthetic mouse events enabled as a touch
   * fallback; they are ignored below as soon as real finger events are
   * seen. */
  SDL_SetHint(SDL_HINT_TOUCH_MOUSE_EVENTS, "1");
  SDL_EventState(SDL_SYSWMEVENT, SDL_IGNORE);

  arcade_cancel(&touches);
  for (int i = 0; i < ttbtn_count; i++)
    tcount[i] = 0;
  touchfinger_seen = false;

  if (joy_inited == 0) {
    if (SDL_Init(SDL_INIT_JOYSTICK) < 0) {
      joy_inited = 2;
    } else {
      joy = SDL_JoystickOpen(0);
      if (!joy) {
        joy_inited = 2;
      } else {
        SDL_JoystickEventState(SDL_ENABLE);
        printf("Joystick enabled\n");
        joy_inited = 1;
      }
    }
  }

  chartyped = 0;
  keytyped = keydown = no_key;
  sdlkeytyped = SDLK_UNKNOWN;
  mouse_button = mouse_x = mouse_y = 0;
  mouse_moved = false;
}

static void handleEvents(void) {
  SDL_Event e;

  while (SDL_PollEvent(&e)) {

    switch (e.type) {
    case SDL_WINDOWEVENT:
       switch (e.window.event)
       {
           case SDL_WINDOWEVENT_FOCUS_LOST:
               while (touches.count)
                 touch_finger_up(touches.items[touches.count - 1].id);
               tt_has_focus = false;
               break;
           case SDL_WINDOWEVENT_FOCUS_GAINED:
               tt_has_focus = true;
               break;
           case SDL_WINDOWEVENT_RESIZED:
               scr_resize_event(e.window.data1, e.window.data2);
               break;
       }
       break;
    case SDL_MOUSEMOTION:
      mouse_x = scr_rotated() ? e.motion.y : e.motion.x;
      mouse_y = scr_rotated() ? SCREENHEI - 1 - e.motion.x : e.motion.y;
      mouse_moved = true;
      if (!touchfinger_seen)
        touch_finger_move(-1, mouse_x, mouse_y);
      break;
    case SDL_JOYAXISMOTION:
      if (e.jaxis.axis == 0) {
        if (e.jaxis.value < -JOYSTICK_DEADZONE) {
          keydown = (ttkey) (keydown | left_key);
        } else
        if (e.jaxis.value > JOYSTICK_DEADZONE) {
          keydown = (ttkey) (keydown | right_key);
        } else
          keydown = (ttkey) (keydown & ~(right_key|left_key));
      }
      if (e.jaxis.axis == 1) {
        if (e.jaxis.value < -JOYSTICK_DEADZONE) {
          keydown = (ttkey) (keydown | up_key);
        } else
        if (e.jaxis.value > JOYSTICK_DEADZONE) {
          keydown = (ttkey) (keydown | down_key);
        } else
          keydown = (ttkey) (keydown & ~(up_key|down_key));
      }
      keytyped = keydown;
      break;
    case SDL_JOYBUTTONDOWN:
      keydown = (ttkey)(keydown | fire_key);
      keytyped = keydown;
      break;
    case SDL_JOYBUTTONUP:
      keydown = (ttkey)(keydown & ~fire_key);
      keytyped = keydown;
      break;
    case SDL_MOUSEBUTTONDOWN:
    case SDL_MOUSEBUTTONUP:
      mouse_x = scr_rotated() ? e.button.y : e.button.x;
      mouse_y = scr_rotated() ? SCREENHEI - 1 - e.button.x : e.button.y;
      mouse_button = e.button.button;
      /* Sailfish port: a mouse click acts as a single finger, only
       * used while the SDL build delivers no finger events. */
      if (!touchfinger_seen && e.button.button == SDL_BUTTON_LEFT) {
        if (e.type == SDL_MOUSEBUTTONDOWN)
          touch_finger_down(-1, mouse_x, mouse_y);
        else
          touch_finger_up(-1);
      }
      break;
    case SDL_FINGERDOWN:
    case SDL_FINGERMOTION:
    case SDL_FINGERUP: {
      if (!touchfinger_seen) {
        touch_finger_up(-1);
        touchfinger_seen = true;
      }
      SDL_FingerID id = e.tfinger.fingerId;
      // Undo the clockwise rotation of the complete game scene.
      int x = int((scr_rotated() ? e.tfinger.y : e.tfinger.x) * SCREENWID);
      int y = int((scr_rotated() ? 1.f - e.tfinger.x : e.tfinger.y) * SCREENHEI);
      if (e.type == SDL_FINGERDOWN)
        touch_finger_down(id, x, y);
      else if (e.type == SDL_FINGERMOTION)
        touch_finger_move(id, x, y);
      else
        touch_finger_up(id);
      break;
    }
    case SDL_QUIT:
      fprintf(stderr, _("Wheee!!\n").c_str());
      exit(0);
      break;

    case SDL_TEXTINPUT:
      if ((e.text.text[0] & 0x80) == 0)
          chartyped = e.text.text[0] & 0x7f;
      else
          chartyped = 0;
      break;

    case SDL_KEYDOWN:
    case SDL_KEYUP:

      ttkey key = no_key;
      for (int tmpk = 0; tmpk < SIZE(ttkeyconv); tmpk++)
        if (ttkeyconv[tmpk].key == e.key.keysym.sym) {
          key = ttkeyconv[tmpk].outval;
          break;
        }

      if (e.key.state == SDL_PRESSED) {

        sdlkeytyped = e.key.keysym.sym;

        keydown = (ttkey)(keydown | key);
        keytyped = (ttkey)(keytyped | key);

      } else {
        keydown = (ttkey)(keydown & ~key);
      }
      break;
    }
  }
}

void key_done(void) {
  SDL_JoystickClose(joy);
}

Uint16 key_keystat(void) {
  handleEvents();
  return keydown;
}

bool key_keypressed(ttkey key) {
  handleEvents();
  return (keytyped & key) != 0;
}

SDL_Keycode key_sdlkey(void) {
  handleEvents();
  SDL_Keycode tmp = sdlkeytyped;
  sdlkeytyped = SDLK_UNKNOWN;
  keytyped = no_key;
  chartyped = 0;
  return tmp;
}

void key_keydatas(SDL_Keycode &sdlkey, ttkey &tkey, char &ch) {
  handleEvents();
  sdlkey = sdlkeytyped;
  tkey = keytyped;
  ch = chartyped;
  sdlkeytyped = SDLK_UNKNOWN;
  keytyped = no_key;
  chartyped = 0;
}


SDL_Keycode key_conv2sdlkey(ttkey k, bool game) {
  int i;

  if (game) {
    for (i = SIZE(ttkeyconv) - 1; i >= 0; i--)
      if (ttkeyconv[i].outval == k)
        return ttkeyconv[i].key;
  } else {
    for (i = 0; i < SIZE(ttkeyconv); i++)
      if (ttkeyconv[i].outval == k)
        return ttkeyconv[i].key;
  }

  return SDLK_UNKNOWN;
}

ttkey key_sdlkey2conv(SDL_Keycode k, bool game) {
  int i;

  if (k != SDLK_UNKNOWN) {
    if (game) {
      for (i = SIZE(ttkeyconv) - 1; i >= 0; i--)
        if (ttkeyconv[i].key == k)
          return ttkeyconv[i].outval;
    } else {
      for (i = 0; i < SIZE(ttkeyconv); i++)
        if (ttkeyconv[i].key == k)
          return ttkeyconv[i].outval;
    }
  }

  return no_key;
}

ttkey key_readkey(void) {
  handleEvents();

  ttkey i = keytyped;

  keytyped = no_key;
  chartyped = 0;
  sdlkeytyped = SDLK_UNKNOWN;

  return i;
}

void wait_for_focus(void) {

  while (!tt_has_focus) {
    SDL_Delay(200);
    handleEvents();
  }

  keytyped = no_key;
  chartyped = 0;
  sdlkeytyped = SDLK_UNKNOWN;
}

char key_chartyped(void) {
  handleEvents();
  int erg = chartyped;
  chartyped = 0;
  return erg;
}

void key_wait_for_none(keyb_wait_proc bg) {

  do {
    handleEvents();
    if (bg) (*bg)();
  } while (keydown);

  keytyped = no_key;
  chartyped = 0;
  sdlkeytyped = SDLK_UNKNOWN;
}

bool key_mouse(Uint16 *x, Uint16 *y, ttkey *bttn) {
  bool tmp = mouse_moved;
  handleEvents();
  switch (mouse_button) {
  default: *bttn = no_key; break;
  }
  mouse_moved = false;
  mouse_button = 0;
  if (tmp) {
    *x = mouse_x;
    *y = mouse_y;
  } else {
    *x = *y = 0;
  }
  return tmp;
}
