/*******************************************************************************************
 * Morte mysteria
 *
 * TODO:
 * - Grenade blastwave
 * - Gull kill animation
 * - Gull death animation
 * - Rest of the uggies
 * - Rest of the loots
 * - Better hitboxes
 * - Lootboxes
 * - Sound effects
 * - Dynamic music
 * - Dynamic uggy spawning
 * - Particle blood
 * - Opening cutscene
 ********************************************************************************************/

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "raylib/raylib.h"
#include "raylib/raymath.h"

#define DOWN (Vector2){0, 1}
#define E 0.00001f
/* 7/4 ratio */
#define ASPECT_RATIO 1.75
/* View[port] height is used to scale the visual size */
#define WINDOW_HEIGHT 800
#define WINDOW_WIDTH (WINDOW_HEIGHT * ASPECT_RATIO)
#define WINDOW_SCALE (WINDOW_HEIGHT / LEVEL_HEIGHT)
#define LEVEL_HEIGHT 400
#define LEVEL_WIDTH 2800
#define BACKGROUND_COLOR (Color){133, 31, 10, 255}

#define MAX_SPEED 666.0f

#define ENTITY_INVINCIBILITY_TIME_SECONDS 0.5

#define PLAYER_MAX_HEALTH 100
#define GULL_ATTACK_DAMAGE 10

#define ANIMATION_FRAME_COUNT_CURSOR 19
#define ANIMATION_LENGTH_MILLIS_CURSOR 750
#define ANIMATION_FRAME_COUNT_GULL 19
#define ANIMATION_LENGTH_MILLIS_GULL 1000

/* Declare a generic struct for continuous collection of items.
 *
 * Struct members:
 * - { size_t length } Amount of items in the collection.
 * - { size_t size} Total amount of slots available for items in the collection
 * (always greater or equal to length).
 * - {ItemType *data} Pointer to the contained data.
 *
 * Some requirements for the operations performed using this struct
 * (invariants):
 * - The items are arranged in continuous sequence i.e., all items in the index
 * range [0, length) are well initialized instances of ItemType.
 * - length is always less than or equal to size.
 * - data should not be indexed past the index length - 1.
 */
#define DECLARE_T_ARRAY(list_type, item_type)                                  \
  typedef struct {                                                             \
    size_t length;                                                             \
    size_t size;                                                               \
    item_type *data;                                                           \
  } list_type;

/* Create an instance of a continuous collection.
 */
#define NEW_T_ARRAY(array_type, item_type, init_size)                          \
  (array_type) {                                                               \
    .length = 0, .size = init_size,                                            \
    .data = malloc(init_size * sizeof(item_type))                              \
  }

/* Get reference to the last item of a continuous collection.
 */
#define LAST_T_ARRAY(array) &array.data[array.length - 1]

/* Remove access to data of an item at the given index.
 */
#define REMOVE_AT_T_ARRAY(array, index)                                        \
  {                                                                            \
    if (index != array.length - 1) {                                           \
      array.data[index] = array.data[array.length - 1];                        \
    }                                                                          \
    if (array.length > 0) {                                                    \
      array.length -= 1;                                                       \
    }                                                                          \
  }

/* Add an element to the end of a static sized block.
 */
#define APPEND_T_BLOCK(list, item)                                             \
  {                                                                            \
    if (list.length < list.size) {                                             \
      list.data[list.length] = item;                                           \
      list.length += 1;                                                        \
    }                                                                          \
  }

/* Add an element to the end of a dynamically growing list.
 */
#define APPEND_T_LIST(list, type, item)                                        \
  {                                                                            \
    if (list.size <= (list.length + 1)) {                                      \
      list.data = realloc(list.data, (list.size * 2) * sizeof(type));          \
      list.size *= 2;                                                          \
    }                                                                          \
    list.data[list.length] = item;                                             \
    list.length += 1;                                                          \
  }

typedef struct {
  const char *data;
  size_t length;
} StrSlice;

StrSlice StrSlice__new(const char *data, size_t length) {
  return (StrSlice){.data = data, .length = length};
}

StrSlice StrSlice__from(const char *s) {
  return (StrSlice){.data = s, .length = strlen(s)};
}

// DEBUG
// -----------------------------------------------------------------------------
enum DEBUG_visual_type {
  DOT,
  RECTANGLE,
  LINE,
  ARROW,
  TEXT,
};

typedef struct {
  enum DEBUG_visual_type type;
  Color color;
  Vector2 position;
  Vector2 size;
  Vector2 end_position;
  int value;
  size_t ui_column;
  StrSlice label;
} DEBUG_visual;

DECLARE_T_ARRAY(DEBUG_visualArray, DEBUG_visual);

typedef struct {
  DEBUG_visualArray draw_queue;
  bool pause_game_after_this_frame;
  size_t ui_column_rows[4];
} DEBUG;

void DEBUG__enqueue(DEBUG *self, DEBUG_visual object) {
  APPEND_T_LIST(self->draw_queue, DEBUG_visual, object);
}

void DEBUG__reset(DEBUG *self) {
  self->draw_queue.length = 0;
  for (size_t i = 0; i < 4; i++) {
    self->ui_column_rows[i] = 0;
  }
}

void DEBUG__draw_point_(DEBUG *self, Vector2 pos, Color color) {
  int size = 12;
  DrawRectangle(pos.x - size / 2, pos.y - size / 2, size, size, color);
}

void DEBUG__draw_point(DEBUG *self, float x, float y, Color color) {
  DEBUG__enqueue(
      self, (DEBUG_visual){.type = DOT, .color = color, .position = {x, y}});
}

void DEBUG__draw_direction(DEBUG *self, float start_x, float start_y,
                           float dir_x, float dir_y, float length,
                           Color color) {
  float scaled_length = 250.0f * (length / MAX_SPEED);
  Vector2 end_position = (Vector2){start_x + dir_x * scaled_length,
                                   start_y + dir_y * scaled_length};

  DEBUG__enqueue(self, (DEBUG_visual){.type = ARROW,
                                      .color = color,
                                      .position = {start_x, start_y},
                                      .end_position = end_position});
}

void DEBUG__draw_line(DEBUG *self, float start_x, float start_y, float end_x,
                      float end_y, Color color) {
  DEBUG__enqueue(self, (DEBUG_visual){.type = LINE,
                                      .color = color,
                                      .position = {start_x, start_y},
                                      .end_position = {end_x, end_y}});
}

void DEBUG__draw_arrow(DEBUG *self, float start_x, float start_y, float end_x,
                       float end_y, Color color) {
  DEBUG__enqueue(self, (DEBUG_visual){.type = ARROW,
                                      .color = color,
                                      .position = {start_x, start_y},
                                      .end_position = {end_x, end_y}});
}

void DEBUG__draw_rectangle(DEBUG *self, Rectangle rec, Color color) {
  DEBUG__enqueue(self, (DEBUG_visual){
                           .type = RECTANGLE,
                           .color = color,
                           .position = {rec.x, rec.y},
                           .size = {rec.width, rec.height},
                       });
}

void DEBUG__draw_colliding(DEBUG *self, Rectangle from, Rectangle to) {
  DEBUG__enqueue(self, (DEBUG_visual){
                           .type = RECTANGLE,
                           .color = YELLOW,
                           .position = {from.x, from.y},
                           .size = {from.width, from.height},
                       });
  DEBUG__enqueue(self, (DEBUG_visual){
                           .type = RECTANGLE,
                           .color = YELLOW,
                           .position = {to.x, to.y},
                           .size = {to.width, to.height},
                       });
  DEBUG__draw_line(self, from.x + from.width / 2, from.y + from.height / 2,
                   to.x + to.width / 2, to.y + to.height / 2, BLUE);
}

void DEBUG__draw_labelled_int(DEBUG *self, size_t ui_column, StrSlice label,
                              int value) {
  DEBUG__enqueue(self, (DEBUG_visual){
                           .type = TEXT,
                           .label = label,
                           .value = value,
                           .color = RED,
                           .ui_column = ui_column,
                       });
}

void DEBUG__draw_in_world(DEBUG *self) {
  for (size_t i = 0; i < self->draw_queue.length; i++) {
    DEBUG_visual object = self->draw_queue.data[i];

    switch (object.type) {
    case DOT:
      DEBUG__draw_point_(self, object.position, object.color);
      break;
    case RECTANGLE:
      Rectangle rec = (Rectangle){object.position.x, object.position.y,
                                  object.size.x, object.size.y};
      // Make it so that the border sticks out of the shape a bit so that it
      // can be seen even if right at the edge of the view frame.
      rec.x -= 2.5f;
      rec.y -= 2.5f;
      rec.width += 5.0f;
      rec.height += 5.0f;
      DrawRectangleLinesEx(rec, 2, object.color);
      break;
    case LINE:
      DrawLineEx(object.position, object.end_position, 4.0f, object.color);
      break;
    case ARROW:
      float size = 2.0f;
      DrawLineEx(object.position, object.end_position, size, object.color);
      /* The arrow tip's edge on the left side of the direction line.
       *     \
       *  -----
       */
      float edge_length = 15.0f;
      Vector2 segment = Vector2Subtract(object.end_position, object.position);
      float arrow_angle = atan2(segment.y, segment.x);
      float l = arrow_angle + PI / 4.0f;
      DrawLineEx(object.end_position,
                 (Vector2){
                     object.end_position.x - cos(l) * edge_length,
                     object.end_position.y - sin(l) * edge_length,
                 },
                 size / 2, object.color);
      /* Then the right side.
       *    \
       * -----
       *    /
       */
      float r = arrow_angle - PI / 4.0f;
      DrawLineEx(object.end_position,
                 (Vector2){
                     object.end_position.x - cos(r) * edge_length,
                     object.end_position.y - sin(r) * edge_length,
                 },
                 size / 2, object.color);
      break;
    }
  }
}

void DEBUG__draw_in_camera(DEBUG *self) {
  for (size_t i = 0; i < self->draw_queue.length; i++) {
    DEBUG_visual object = self->draw_queue.data[i];

    switch (object.type) {
    case TEXT:
      int font_size = 35;
      char text[64] = {0};
      char label[32] = {0};
      strncpy(label, object.label.data, object.label.length);
      sprintf(text, "%s %d", label, object.value);
      int text_width = MeasureText(text, font_size);
      float x_offset = text_width + 15.0f;

      float row = self->ui_column_rows[object.ui_column];
      self->ui_column_rows[object.ui_column]++;

      // FIXME: Why does the text "fall" down out of frame on gameover?
      Vector2 margin = {35.0f, 35.0f};
      Vector2 padding = {25.0f, 0.0f};
      Vector2 position = {
          .x = (float)WINDOW_WIDTH - margin.x -
               (WINDOW_WIDTH / 4 * (3 - object.ui_column)) - padding.x,
          .y = margin.y + row * font_size + padding.y,
      };

      DrawText(text, position.x - x_offset, position.y, font_size, GREEN);
      break;
    }
  }
}

void DEBUG__free(DEBUG *self) { free(self->draw_queue.data); }

// -----------------------------------------------------------------------------

// Return random number between 0 and 1 inclusive.
float frand() { return (float)rand() / (float)RAND_MAX; }

bool float__eq(float a, float b) { return b - E < a && a < b + E; }

bool float__is_positive(float a) { return !float__eq(a, 0.0f) && -E < a; }

float float__lerp(float a, float b, float t) { return (1.0f - t) * a + t * b; }

float float__ease_in(float t) { return 1.0f - cosf(t * PI / 2.0f); }

float float__ease_out(float t) { return sinf(t * PI / 2.0f); }

bool Vector2__eq(Vector2 a, Vector2 b) {
  return float__eq(a.x, b.x) && float__eq(a.y, b.y);
}

Vector2 Rectangle__relative_center(Rectangle self) {
  return (Vector2){self.width / 2.0f, self.height / 2.0f};
}

Vector2 Rectangle__absolute_center(Rectangle self) {
  return Vector2Add((Vector2){self.x, self.y},
                    Rectangle__relative_center(self));
}

typedef struct {
  float delta;
  double elapsed;
} Time;

typedef struct {
  Rectangle aabb;
  float mass;
  float inverse_mass;
  Vector2 velocity;
  /* This stores interactions for physics simulation during a single frame. */
  Vector2 impulse;
} PhysicsBody;

typedef struct {
  bool happened;
  float depth;
  /* This is the direction where the collider was moving when collision
   * happened. */
  Vector2 direction;
} Collision;

PhysicsBody PhysicsBody__new(Rectangle aabb, float mass) {
  PhysicsBody self;
  self.aabb = aabb;
  self.mass = mass;
  self.inverse_mass = 1.0f / mass;
  self.velocity = (Vector2){0, 0};
  self.impulse = (Vector2){0, 0};
  return self;
}

/* Return if and how self collides to other.
 *
 * ## Kudos:
 * -
 * https://gamedevelopment.tutsplus.com/tutorials/how-to-create-a-custom-2d-physics-engine-the-basics-and-impulse-resolution--gamedev-6331
 * - https://textbooks.cs.ksu.edu/cis580/04-collisions/index.html
 */
Collision PhysicsBody__colliding(PhysicsBody self, PhysicsBody other) {
  Vector2 self_half =
      Vector2Scale((Vector2){self.aabb.width, self.aabb.height}, 0.5f);
  Vector2 other_half =
      Vector2Scale((Vector2){other.aabb.width, other.aabb.height}, 0.5f);
  Vector2 distance = {
      other.aabb.x + other_half.x - (self.aabb.x + self_half.x),
      other.aabb.y + other_half.y - (self.aabb.y + self_half.y),
  };

  Vector2 overlap = {self_half.x + other_half.x - fabs(distance.x),
                     self_half.y + other_half.y - fabs(distance.y)};

  Collision collision = {.happened = false};
  if (float__is_positive(overlap.x) && float__is_positive(overlap.y)) {
    collision.happened = true;
    if (overlap.x < overlap.y) {
      collision.depth = overlap.x;
      collision.direction = (Vector2){distance.x > 0 ? 1 : -1, 0};
    } else {
      collision.depth = overlap.y;
      collision.direction = (Vector2){0, distance.y > 0 ? 1 : -1};
    }
  }

  return collision;
}

typedef struct {
  Texture2D *content;
  size_t frame_count;
} Frames;

/* Load animation frames from a string template filepath using zero-left-padded
 * indexes [0, `frame_count`).
 *
 * NOTE: This method assumes using the `template` will yield constant length
 * strings (as per the padding condition).
 *
 * NOTE: The maximum path length cannot exceed 500 ASCII-characters.
 */
Frames Frames__from_path_template(const char *path_template,
                                  size_t frame_count) {
  Texture2D *content = malloc(frame_count * sizeof(Texture2D));
  // Limit path length to 500 characters.
  char filename[501];
  for (size_t i = 0; i < frame_count; i++) {
    sprintf(filename, path_template, (int)i + 1);
    content[i] = LoadTexture(filename);
  }
  return (Frames){content, frame_count};
}

enum AnimationState { STOPPED, PLAYING_ONCE, LOOPING };

enum AnimationTiming { LINEAR, EASE_IN, EASE_OUT };

typedef struct {
  bool is_mirrored;
  enum AnimationState state;
  size_t current_frame;
  unsigned elapsed_ms;
  // Duration of the whole animation in milliseconds.
  unsigned length_ms;
  enum AnimationTiming timing;
  Color color;
  // The amount of frames is used to tell if the animation should be drawn at
  // all ("is some").
  Frames frames;
} Animation;

/* Copy `frames` for animation.
 */
Animation Animation__from_frames(Frames frames) {
  Animation self;
  self.is_mirrored = false;
  self.state = STOPPED;
  self.frames = frames;
  self.current_frame = 0;
  self.elapsed_ms = 0;
  self.timing = LINEAR;
  self.color = WHITE;

  return self;
}

void Animation__update(Animation *self, Time time) {
  if (self->state == STOPPED) {
    return;
  }

  self->elapsed_ms += 1000 * time.delta;
  float t = fmin(1.0f, (float)self->elapsed_ms / (float)self->length_ms);
  float tt = 0;

  switch (self->timing) {
  case LINEAR:
    tt = t;
    break;
  case EASE_IN:
    tt = float__ease_in(t);
    break;
  case EASE_OUT:
    tt = float__ease_out(t);
    break;
  }

  self->current_frame = tt * self->frames.frame_count;

  if (self->current_frame >= self->frames.frame_count) {
    self->current_frame = 0;
    self->elapsed_ms = 0;

    if (self->state == PLAYING_ONCE) {
      self->state = STOPPED;
    }
  }
}

void Frames__free(Frames self) {
  for (size_t i = 0; i < self.frame_count; i++) {
    UnloadTexture(self.content[i]);
  }

  free(self.content);
}

/* This enum works as a mask to match into the different categories of
 * EntityTypes (poor man's polymorphism).
 */
enum EntityCategory {
  PROP = 0,
  UGGY,
  LOOT,
};

// TODO: Set up these int-values so that they could actually be used as
// bitmasks for tag-based interactions e.g., GULL should hit all PROPS, weapon
// LOOTS and UGGIES except other GULLS => gull.collision_mask = PROP | (LOOT &
// ~(MUSHROOM | WINE)) | (UGGY & ~GULL);
enum EntityType {
  WALL = 0,
  BLAST_WAVE,

  WACKO,
  HAND,
  SNAKE,
  GULL,
  PRIEST,

  GRENADE,
  HAT,
  CANNABIS,
  SAW,
  MUSHROOM,
  WINE,

  STUB
};

const char *const EntityType__to_string(enum EntityType self) {
  switch (self) {
  case WALL:
    return "Wall";
  case BLAST_WAVE:
    return "Blast Wave";
  case WACKO:
    return "Wacko";
  case HAND:
    return "Hand";
  case SNAKE:
    return "Snake";
  case GULL:
    return "Gull";
  case PRIEST:
    return "Priest";
  case GRENADE:
    return "Grenade";
  case HAT:
    return "Hat";
  case CANNABIS:
    return "Cannabis";
  case SAW:
    return "Saw";
  case MUSHROOM:
    return "Mushroom";
  case WINE:
    return "Wine";
  default:
    return "Undefined EntityType";
  }
};

enum EntityState {
  REMOVED = 0, /* This state doubles as flag to remove entities at runtime. */
  ACTIVE,
  DRAGGING,
  DRAGGED,
};

const char *const EntityState__to_string(enum EntityState self) {
  switch (self) {
  case ACTIVE:
    return "None";
  case DRAGGING:
    return "Dragging";
  case DRAGGED:
    return "Dragged";
  default:
    return "UNDEFINED";
  }
}

/* Represents objects/characters in the game world.
 */
typedef struct Entity {
  enum EntityCategory category;
  enum EntityType type;
  enum EntityState state;
  PhysicsBody body;
  Animation animation;
  double spawn_time;
  // For UGGY category.
  /////////////
  // Amount of health.
  int health;
  // Amount of dealing damage.
  int damage;
  // Amount of damage received during update.
  int hurt;
  // For UGGY category.
  double hurt_time;
  // For PRIEST type.
  Texture2D eye_texture;
  // For GULL type. Zero is none.
  size_t drag_target_handle;
  // For GRENADE type.
  float rotation;
} Entity;

Entity Entity__new(enum EntityType type, PhysicsBody body,
                   Animation animation) {
  Entity self;
  if (type < (int)GRENADE) {
    if (type < (int)WACKO) {
      self.category = PROP;
    } else {
      self.category = UGGY;
    }
  } else {
    self.category = LOOT;
  }
  self.type = type;
  self.state = ACTIVE;
  self.body = body;
  self.animation = animation;
  self.spawn_time = 0.0;
  self.health = 0;
  self.damage = 0;
  self.hurt = 0;
  self.hurt_time = 0.0;
  self.drag_target_handle = 0;
  self.rotation = 0.0f;
  return self;
}

typedef struct {
  bool move_right;
  bool move_left;
  bool jump;
  bool throw_grenade;
  // In-world coordinate of where player is aiming at time of shoot.
  Vector2 cursor_position;
} UserInput;

typedef struct {
  Vector2 position;
  Texture2D texture;
} Background;

typedef struct {
  Vector2 *origin;
  Vector2 offset;
} ChildObject;

float degrees_between(Vector2 from, Vector2 to) {
  float radians = atan2(to.y - from.y, to.x - from.x);
  return radians * (180.0f / PI);
}

enum CollisionEventType {
  NOT_COLLIDING,
  COLLISION_ENTER,
  COLLIDING,
  COLLISION_EXIT,
};

const char *const CollisionEventType__to_string(enum CollisionEventType self) {
  switch (self) {
  case NOT_COLLIDING:
    return "Not Colliding";
  case COLLISION_ENTER:
    return "Collision Enter";
  case COLLIDING:
    return "Colliding";
  case COLLISION_EXIT:
    return "Collision Exit";
  }
}

/* Abstraction to help me think about how an actor acts when it collides to
 * a target instead of shuffling both entities' behavior in the same scope.
 */
typedef struct {
  enum CollisionEventType type;
  // Elapsed game time in seconds at the time of the event.
  double time_stamp;
  Collision collision;
  size_t actor_handle;
  size_t target_handle;
} CollisionEvent;

typedef struct {
  Texture2D border;
  Texture2D cross[2];
} UI;

typedef struct {
  float player_walk_speed;
  float player_jump_speed;
  Vector2 grenade_launch_velocity;
} MorteGameConstants;

const MorteGameConstants DEFAULT_MORTE_GAME_CONSTANTS = {
    .player_walk_speed = 100.0f,
    .player_jump_speed = 350.0f,
    .grenade_launch_velocity = (Vector2){500, -250},
};

/* Enum for different visual assets of entities. */
enum MorteGameAsset {
  ASSET__CURSOR = 0,
  ASSET__GULL,
  ASSET__PRIEST,
  ASSET__PRIEST_EYE,
  ASSET__GRENADE,

  ASSET__STUB
};

DECLARE_T_ARRAY(EntityArray, Entity);
DECLARE_T_ARRAY(CollisionEventArray, CollisionEvent);

typedef struct {
  bool is_paused;
  bool is_game_over;
  MorteGameConstants constants;
  Vector2 view_size;
  float gravity;
  UserInput user_input;
  Frames assets[ASSET__STUB + 1];
  Animation cursor_animation;
  Camera2D camera;
  // Convenience handle to the player Entity.
  Entity *player;
  EntityArray entities;
  CollisionEventArray collisions;

  // TODO: Just forget this and put it in animations -collection.
  Background backgrounds[3];
  UI ui;
  DEBUG *debug;
} MorteGame;

void MorteGame__free(MorteGame *self) {
  for (size_t i = 0; i < ASSET__GRENADE + 1; i++) {
    Frames__free(self->assets[i]);
  }

  free(self->entities.data);

  for (size_t i = 0; i < 3; i++) {
    UnloadTexture(self->backgrounds[i].texture);
  }

  UnloadTexture(self->ui.border);

  free(self->collisions.data);
}

Entity *MorteGame__add_entity(MorteGame *self, Entity entity) {
  APPEND_T_BLOCK(self->entities, entity);

  Entity *ptr = LAST_T_ARRAY(self->entities);
  printf("Added Entity %s (%p)\n", EntityType__to_string(entity.type), ptr);
  return ptr;
}

void MorteGame__remove_entity(MorteGame *self, size_t entity_idx) {
  Entity *entity = &self->entities.data[entity_idx];
  printf("Removing Entity %s [%ld] (%p)\n", EntityType__to_string(entity->type),
         entity_idx, entity);

  // Switch the collisions of removed to those of the replacing entity and
  // update any references to the replacing entity and its new entity_idx.
  CollisionEvent noop = {.type = NOT_COLLIDING};
  size_t last = (self->entities.length - 1);
  for (size_t i = 0; i < self->entities.length; i++) {
    size_t row_i = last * self->entities.length + i;
    size_t column_i = i * self->entities.length + last;
    CollisionEvent row_item = self->collisions.data[row_i];
    CollisionEvent col_item = self->collisions.data[column_i];
    self->collisions.data[row_i] = noop;
    self->collisions.data[column_i] = noop;

    // Update references to the replacing identity.
    row_item.actor_handle = entity_idx;
    col_item.target_handle = entity_idx;

    self->collisions.data[entity_idx * self->entities.length + i] = row_item;
    self->collisions.data[i * self->entities.length + entity_idx] = col_item;
  }

  REMOVE_AT_T_ARRAY(self->entities, entity_idx);
}

void MorteGame__update_user_input(MorteGame *self) {
  self->user_input = (UserInput){
      .move_right = IsKeyDown(KEY_D),
      .move_left = IsKeyDown(KEY_A),
      .jump = IsKeyDown(KEY_W),
      .throw_grenade = IsKeyPressed(KEY_SPACE),
      .cursor_position = GetScreenToWorld2D(GetMousePosition(), self->camera),
  };
}

/* Check for and report collisions between physics bodies preventing.
 */
void MorteGame__collisions(MorteGame *self, Time time) {
  // "Reset" the collision buffer to append new ones in the loop (the data
  // stays in place allowing for checking of previous collision event while
  // processing).
  self->collisions.length = 0;

  for (size_t i = 0; i < self->entities.length; i++) {
    Entity *a = &self->entities.data[i];

    for (size_t j = 0; j < self->entities.length; j++) {
      Entity *b = &self->entities.data[j];

      if (i == j || a->state == REMOVED || b->state == REMOVED) {
        CollisionEvent noop = {.type = NOT_COLLIDING};
        APPEND_T_BLOCK(self->collisions, noop);
        continue;
      }

      size_t k = i * self->entities.length + j;

      Collision collision = PhysicsBody__colliding(a->body, b->body);

      // NOTE: Not initializing .type field here...
      CollisionEvent event = (CollisionEvent){.actor_handle = i,
                                              .target_handle = j,
                                              .collision = collision,
                                              .time_stamp = time.elapsed};

      enum CollisionEventType previous_event_type =
          self->collisions.data[k].type;

      // ...but here.
      if (collision.happened) {
        if (previous_event_type == COLLIDING ||
            previous_event_type == COLLISION_ENTER) {
          event.type = COLLIDING;
        } else {
          event.type = COLLISION_ENTER;
        }
      } else if (previous_event_type == COLLIDING ||
                 previous_event_type == COLLISION_ENTER) {
        // FIXME: For some reason this is set even if no previous enter (Gull
        // <> Grenade)...
        event.type = COLLISION_EXIT;
      } else {
        event.type = NOT_COLLIDING;
      }

      APPEND_T_BLOCK(self->collisions, event);

      if (self->debug) {
        if (collision.happened) {
          DEBUG__draw_colliding(self->debug, a->body.aabb, b->body.aabb);
        }
      }
    }
  }
}

Entity *MorteGame__spawn_entity(MorteGame *self, enum EntityType type,
                                Time time) {
  printf("Spawning entity '%s'\n", EntityType__to_string(type));

  // Prepare stubs.
  // TODO: Way to make these static?
  Animation animation = Animation__from_frames(self->assets[ASSET__STUB]);
  PhysicsBody body =
      PhysicsBody__new((Rectangle){LEVEL_WIDTH / 2, LEVEL_HEIGHT / 2,
                                   self->assets[ASSET__STUB].content[0].width,
                                   self->assets[ASSET__STUB].content[0].height},
                       0);

  Entity entity = Entity__new(type, body, animation);

  switch (type) {
  case WALL:
    break;
  case BLAST_WAVE:
    break;

  case WACKO:
    break;
  case HAND:
    break;
  case SNAKE:
    break;
  case GULL:
    animation = Animation__from_frames(self->assets[ASSET__GULL]);
    animation.length_ms = ANIMATION_LENGTH_MILLIS_GULL;
    animation.state = LOOPING;

    float half = self->view_size.x / 2;
    Vector2 gull_spawn = {
        // Pick random spot around current view center.
        self->camera.target.x +
            Clamp(self->view_size.x * (frand() - 0.5f), -half,
                  half - self->assets[ASSET__GULL].content[0].width),
        // Spawn above from the sky.
        self->camera.target.y - self->assets[ASSET__GULL].content[0].height};

    body = PhysicsBody__new((Rectangle){gull_spawn.x, gull_spawn.y,
                                        animation.frames.content[0].width,
                                        animation.frames.content[0].height},
                            20);

    // Apply gravity which currently only concerns entities _moving_ in the air.
    body.velocity.y = 1.0f;

    entity = Entity__new(GULL, body, animation);
    break;
  case PRIEST:
    if (self->player != NULL) {
      puts("\033[31mAttempted adding player twice\033[0m");
      exit(1);
    }

    animation = Animation__from_frames(self->assets[ASSET__PRIEST]);

    body = PhysicsBody__new(
        (Rectangle){-LEVEL_WIDTH / 2,
                    LEVEL_HEIGHT - animation.frames.content[0].height,
                    animation.frames.content[0].width,
                    animation.frames.content[0].height},
        100);

    entity = Entity__new(PRIEST, body, animation);

    entity.health = PLAYER_MAX_HEALTH;
    // TODO: Make into an animation for blinking eyes?
    entity.eye_texture = self->assets[ASSET__PRIEST_EYE].content[0];
    break;

  case GRENADE:
    animation = Animation__from_frames(self->assets[ASSET__GRENADE]);
    animation.length_ms = 200;
    animation.timing = EASE_IN;
    animation.state = PLAYING_ONCE;

    Vector2 offset = {
        self->player->body.aabb.x + self->player->body.aabb.width / 2 +
            (self->player->animation.is_mirrored ? -1.0f : 0.0f) *
                animation.frames.content[0].width * 2.0f,
        self->player->body.aabb.y + self->player->body.aabb.height / 2.0f -
            animation.frames.content[0].height};
    body = PhysicsBody__new((Rectangle){offset.x, offset.y,
                                        animation.frames.content[0].width,
                                        animation.frames.content[0].height},
                            50);

    // Direct from the side of player character's current orientation.
    float throw_direction = (self->player->animation.is_mirrored) ? -1 : 1;
    // Throw.
    body.velocity = Vector2Add(
        self->player->body.velocity,
        (Vector2){self->constants.grenade_launch_velocity.x * throw_direction,
                  self->constants.grenade_launch_velocity.y});

    entity = Entity__new(GRENADE, body, animation);
    break;
  case HAT:
    break;
  case CANNABIS:
    break;
  case SAW:
    break;
  case MUSHROOM:
    break;
  case WINE:
    break;
  case STUB:
    // Noop.
    break;
  }

  entity.spawn_time = time.elapsed;

  return MorteGame__add_entity(self, entity);
}

void MorteGame__spawn_entity_at(MorteGame *self, enum EntityType type,
                                Time time, Vector2 position) {
  Entity *entity = MorteGame__spawn_entity(self, type, time);
  entity->body.aabb.x = position.x;
  entity->body.aabb.y = position.y;
}

void MorteGame__resolve_collision_WALL(MorteGame *self, CollisionEvent event) {}

void MorteGame__resolve_collision_BLAST_WAVE(MorteGame *self,
                                             CollisionEvent event) {
  Entity *actor = &self->entities.data[event.actor_handle];
  Entity *target = &self->entities.data[event.target_handle];

  if (target->category == UGGY) {
    target->hurt = actor->damage;
  }
}

void MorteGame__resolve_collision_WACKO(MorteGame *self, CollisionEvent event) {
}

void MorteGame__resolve_collision_HAND(MorteGame *self, CollisionEvent event) {}

void MorteGame__resolve_collision_SNAKE(MorteGame *self, CollisionEvent event) {
}

void MorteGame__resolve_collision_GULL(MorteGame *self, CollisionEvent event) {
  Entity *actor = &self->entities.data[event.actor_handle];
  Entity *target = &self->entities.data[event.target_handle];

  switch (target->type) {
  case PRIEST:
    switch (event.type) {
    case COLLISION_ENTER:
      if (actor->state == ACTIVE && target->state == ACTIVE) {
        // Pick up the priest with talons.
        actor->state = DRAGGING;
        target->state = DRAGGED;
        // TODO: Lol to not go insane with updating all these references to
        // other entities, need some reference table that is updated and stays
        // the same memory-location wise xd. "EntityRegistry"???
        actor->drag_target_handle = event.target_handle;
      }
      break;
    case COLLISION_EXIT:
      // Set Priest finally free.
      target->state = ACTIVE;
      break;
    }
    break;
  }
}

void MorteGame__resolve_collision_PRIEST(MorteGame *self,
                                         CollisionEvent event) {}

void MorteGame__resolve_collision_GRENADE(MorteGame *self, CollisionEvent event,
                                          Time time) {
  Entity *actor = &self->entities.data[event.actor_handle];
  Entity *target = &self->entities.data[event.target_handle];

  if (target->category == UGGY && target->type != PRIEST) {
    // Blow the grenade up.
    MorteGame__spawn_entity_at(
        self, BLAST_WAVE, time,
        (Vector2){actor->body.aabb.x, actor->body.aabb.y});
    actor->state = REMOVED;
  }
}

void MorteGame__resolve_collision_HAT(MorteGame *self, CollisionEvent event) {}

void MorteGame__resolve_collision_CANNABIS(MorteGame *self,
                                           CollisionEvent event) {}

void MorteGame__resolve_collision_SAW(MorteGame *self, CollisionEvent event) {}

void MorteGame__resolve_collision_MUSHROOM(MorteGame *self,
                                           CollisionEvent event) {}

void MorteGame__resolve_collision_WINE(MorteGame *self, CollisionEvent event) {}

/* Select the matching method to handle collision for the event.actor. */
void MorteGame__resolve_collision(MorteGame *self, CollisionEvent event,
                                  Time time) {
  if (event.type == NOT_COLLIDING) {
    return;
  }

  Entity *actor = &self->entities.data[event.actor_handle];
  Entity *target = &self->entities.data[event.target_handle];

  // printf("%-15s : %-8s [%ld] (%p) <> %-8s [%ld] (%p)\n",
  //        CollisionEventType__to_string(event.type),
  //        EntityType__to_string(event.actor->type), event.actor_handle,
  //        event.actor, EntityType__to_string(event.target->type),
  //        event.target_handle, event.target);

  // Broader category-based collisions.
  if (actor->category == UGGY) {
    switch (target->type) {
    case WALL:
      // Separate the collider from the wall.
      actor->body.aabb.x -= event.collision.direction.x * event.collision.depth;
      actor->body.aabb.y -= event.collision.direction.y * event.collision.depth;

      // Stop when dropping onto a platform.
      if (float__eq(event.collision.direction.y, DOWN.y)) {
        actor->body.velocity.y = 0;
        actor->body.impulse.y = 0;
      }
      break;
    }
  }

  // Finer type-based collisions.
  switch (actor->type) {
    /////////////////////////////////////////////////////////////////////////////
    // PROPS
  case WALL:
    MorteGame__resolve_collision_WALL(self, event);
    break;
  case BLAST_WAVE:
    MorteGame__resolve_collision_BLAST_WAVE(self, event);
    break;
    /////////////////////////////////////////////////////////////////////////////
    // UGGIES
  case WACKO:
    MorteGame__resolve_collision_WACKO(self, event);
    break;
  case HAND:
    MorteGame__resolve_collision_HAND(self, event);
    break;
  case SNAKE:
    MorteGame__resolve_collision_SNAKE(self, event);
    break;
  case GULL:
    MorteGame__resolve_collision_GULL(self, event);
    break;
  case PRIEST:
    MorteGame__resolve_collision_PRIEST(self, event);
    break;
    /////////////////////////////////////////////////////////////////////////////
    // LOOT
  case GRENADE:
    MorteGame__resolve_collision_GRENADE(self, event, time);
    break;
  case HAT:
    MorteGame__resolve_collision_HAT(self, event);
    break;
  case CANNABIS:
    MorteGame__resolve_collision_CANNABIS(self, event);
    break;
  case SAW:
    MorteGame__resolve_collision_SAW(self, event);
    break;
  case MUSHROOM:
    MorteGame__resolve_collision_MUSHROOM(self, event);
    break;
  case WINE:
    MorteGame__resolve_collision_WINE(self, event);
    break;
  }
}

/* While keeping the view inside the level bounds, focus camera's center on
 * the `object` center.
 */
void MorteGame__focus_view_on(MorteGame *self, Rectangle object) {
  // Offset the target if moving too close to level edges.
  self->camera.target =
      // Floor()ing prevents jittering when moving the camera along.
      (Vector2){floor(Clamp(object.x + object.width / 2,
                            -LEVEL_WIDTH / 2 + self->view_size.x / 2,
                            LEVEL_WIDTH / 2 - self->view_size.x / 2)),
                fmax(object.y + (object.height - LEVEL_HEIGHT), 0)};

  self->camera.offset = (Vector2){self->view_size.x, 0};

  if (self->debug) {
    DEBUG__draw_point(self->debug, self->camera.target.x, self->camera.target.y,
                      GREEN);
    DEBUG__draw_point(self->debug,
                      self->camera.target.x - self->camera.offset.x,
                      self->camera.target.y - self->camera.offset.y, SKYBLUE);
    DEBUG__draw_point(self->debug, 0, 0, WHITE);
  }
}

MorteGame MorteGame__initialize(DEBUG *debug_instance, Time time) {
  MorteGame game = {
      .is_paused = false,
      .is_game_over = false,
      .constants = DEFAULT_MORTE_GAME_CONSTANTS,
      .gravity = 10.0f,
      .player = NULL,
      .entities = NEW_T_ARRAY(EntityArray, Entity, 256),
      // NOTE: Must be the size of entities array squared!
      .collisions = NEW_T_ARRAY(CollisionEventArray, CollisionEvent, 256 * 256),
      .debug = debug_instance,
  };

  game.camera = (Camera2D){0};
  game.camera.zoom = WINDOW_SCALE;
  game.view_size = Vector2Scale((Vector2){WINDOW_WIDTH, WINDOW_HEIGHT},
                                1.0f / game.camera.zoom);

  // ---------------------------------------------------------------------------
  // Load content.
  game.assets[ASSET__STUB] = Frames__from_path_template("content/stub.png", 1);
  game.assets[ASSET__GULL] = Frames__from_path_template(
      "content/uggies/gull/lokki%04d.png", ANIMATION_FRAME_COUNT_GULL);
  game.assets[ASSET__CURSOR] = Frames__from_path_template(
      "content/kursori/kursori00%02d.png", ANIMATION_FRAME_COUNT_CURSOR);
  game.assets[ASSET__PRIEST] =
      Frames__from_path_template("content/uggies/pappi.png", 1);
  game.assets[ASSET__PRIEST_EYE] =
      Frames__from_path_template("content/silma.png", 1);
  game.assets[ASSET__GRENADE] =
      Frames__from_path_template("content/loot/grenade.png", 1);

  // Initialize entities.
  game.cursor_animation = Animation__from_frames(game.assets[ASSET__CURSOR]);
  game.cursor_animation.length_ms = ANIMATION_LENGTH_MILLIS_CURSOR;
  game.cursor_animation.state = LOOPING;

  game.player = MorteGame__spawn_entity(&game, PRIEST, time);
  // Initial focus to set spawn points relative to priest.
  MorteGame__focus_view_on(&game, game.player->body.aabb);

  if (game.debug) {
    MorteGame__spawn_entity(&game, GULL, time);
  }

  game.ui = (UI){.border = LoadTexture("content/border.png"),
                 .cross = {LoadTexture("content/cross/vertical.png"),
                           LoadTexture("content/cross/horizontal.png")}};

  Texture2D background0 = LoadTexture("content/tausta/tausta-0.jpg");
  game.backgrounds[0] = (Background){.texture = background0,
                                     .position = {-background0.width / 2, 0}};
  Texture2D background1 = LoadTexture("content/tausta/tausta-1.png");
  game.backgrounds[1] = (Background){.texture = background1,
                                     .position = {-background1.width / 2, 0}};
  Texture2D background2 = LoadTexture("content/tausta/edusta.png");
  game.backgrounds[2] = (Background){
      .texture = background2,
      .position = {-background2.width / 2, LEVEL_HEIGHT - background2.height}};
  // ---------------------------------------------------------------------------

  // ---------------------------------------------------------------------------
  // Initialize level
  srand(666);
  game.constants = DEFAULT_MORTE_GAME_CONSTANTS;

  // Ground.
  MorteGame__add_entity(
      &game,
      Entity__new(
          WALL,
          PhysicsBody__new(
              (Rectangle){-LEVEL_WIDTH / 2, LEVEL_HEIGHT, LEVEL_WIDTH, 50}, 0),
          (Animation){.frames = {.frame_count = 0}}));

  // Left wall.
  MorteGame__add_entity(
      &game, Entity__new(WALL,
                         PhysicsBody__new((Rectangle){-LEVEL_WIDTH / 2 - 50, 0,
                                                      50, LEVEL_HEIGHT},
                                          0),
                         (Animation){.frames = {.frame_count = 0}}));

  // Right wall.
  MorteGame__add_entity(
      &game,
      Entity__new(WALL,
                  PhysicsBody__new(
                      (Rectangle){LEVEL_WIDTH / 2, 0, 50, LEVEL_HEIGHT}, 0),
                  (Animation){.frames = {.frame_count = 0}}));

  game.gravity = 10.0f;
  // ---------------------------------------------------------------------------

  return game;
}

/* (What a mess this function's idea is...) */
MorteGame MorteGame__reset(MorteGame *self, DEBUG *debug_instance, Time time) {
  if (self != NULL) {
    MorteGame__free(self);
    *self = MorteGame__initialize(debug_instance, time);
    return *self;
  } else {
    MorteGame game = MorteGame__initialize(debug_instance, time);
    return game;
  }
}

void MorteGame__behave_entity(MorteGame *self, size_t entity_idx, Time time) {
  Entity *entity = &self->entities.data[entity_idx];
  switch (entity->type) {
  case WALL:
    break;
  case BLAST_WAVE:
    // Keep expanding until certain size.
    float t = (time.elapsed - entity->spawn_time) / 0.3;
    if (t < 1.0) {
      float tt = float__ease_out(t);
      Vector2 base_size = {
          entity->animation.frames.content[entity->animation.current_frame]
              .width,
          entity->animation.frames.content[entity->animation.current_frame]
              .height};
      float d = 1.0 + tt;

      Vector2 scaled = Vector2Scale(base_size, d);
      Vector2 diff = {scaled.x - entity->body.aabb.width,
                      scaled.y - entity->body.aabb.height};
      entity->body.aabb.width = scaled.x;
      entity->body.aabb.height = scaled.y;
      entity->body.aabb.x -= diff.x / 2;
      entity->body.aabb.y -= diff.y / 2;

      entity->animation.color.a = (1.0f - tt) * 255;
    } else {
      entity->state = REMOVED;
    }
    break;
  case WACKO:
    break;
  case HAND:
    break;
  case SNAKE:
    break;
  case GULL:
    if (entity->state == DRAGGING) {
      Entity *drag_target = &self->entities.data[entity->drag_target_handle];
      if (entity->body.aabb.y < 30.0f) {
        // Drop the target to ground.
        entity->state = ACTIVE;
        drag_target->body.velocity = Vector2Scale(entity->body.velocity, 0.5f);
        drag_target = NULL;
      } else {
        // Keep pulling the target higher into the sky.
        entity->body.impulse = (Vector2){
            .x = entity->body.velocity.x * Clamp(frand(), 0.8f, 1.0f),
            .y = -500.0 * Clamp(frand(), 0.8f, 1.0f),
        };

        // Position the drag target with the grabbing talons.
        Vector2 actor_center = Rectangle__absolute_center(entity->body.aabb);
        drag_target->body.aabb.x =
            actor_center.x - drag_target->body.aabb.width / 2.1f;
        drag_target->body.aabb.y = actor_center.y + entity->body.aabb.y / 4.0f;

        // Prevent accumulating gravity on drag target while airborne.
        drag_target->body.velocity = (Vector2){0};
      }
    }
    if (entity->body.aabb.y > 30.0f) {
      entity->body.impulse.y = -420.0f * Clamp(frand(), 0.8f, 1.0f);
    }

    float floating = fmin(130.0f, fabs(130.0f - entity->body.velocity.x));
    float d = Rectangle__absolute_center(self->player->body.aabb).x -
              Rectangle__absolute_center(entity->body.aabb).x;
    float homing = d > 0.0f ? 1.0f : -1.0f;
    entity->body.impulse.x = floating * homing * Clamp(frand(), 0.8f, 1.0f);
    break;
  case PRIEST:
    // Game over.
    if (entity->health <= 0) {
      self->is_game_over = true;
    }
    // Movement control.
    Vector2 horizontal = (Vector2){0};
    // Horizontal.
    if (self->user_input.move_right) {
      horizontal.x = self->constants.player_walk_speed;
      entity->animation.is_mirrored = false;
    } else if (self->user_input.move_left) {
      horizontal.x = -self->constants.player_walk_speed;
      entity->animation.is_mirrored = true;
    } else {
      // Stop immediately.
      horizontal.x = 0;
    }

    bool on_ground = float__eq(self->player->body.velocity.y, 0);
    if (on_ground) {
      // Apply straight to velocity in order to avoid having to wait speeding
      // up.
      entity->body.velocity.x = horizontal.x;

      // Jump from the ground into the air.
      if (self->user_input.jump) {
        entity->body.velocity.y = -self->constants.player_jump_speed;
      }
    } else {
      // Make air-strafing a bit harder than ground movement.
      entity->body.impulse.x = horizontal.x * 2.0f;
    }

    switch (entity->state) {
    case DRAGGED:
      entity->hurt -= GULL_ATTACK_DAMAGE;
      break;
    case ACTIVE:
      if (self->user_input.throw_grenade) {
        MorteGame__spawn_entity(self, GRENADE, time);
      }
    }

    break;
  case GRENADE:
    float spin_multiplier =
        Vector2Length(entity->body.velocity) /
        Vector2Length(self->constants.grenade_launch_velocity);
    entity->rotation += 10.0f * spin_multiplier;

    if (!CheckCollisionRecs(
            entity->body.aabb,
            (Rectangle){-LEVEL_WIDTH / 2, 0, LEVEL_WIDTH, LEVEL_HEIGHT})) {
      entity->state = REMOVED;
    }
    break;
  }

  // Consider gravity.
  if (entity->category != PROP && !float__eq(entity->body.velocity.y, 0)) {
    // Only apply gravity on objects moving in the air.
    entity->body.impulse.y += self->gravity * entity->body.mass;
  }

  // Consider damage.
  if (entity->hurt != 0 &&
      entity->hurt_time + ENTITY_INVINCIBILITY_TIME_SECONDS < time.elapsed) {
    entity->health -= GULL_ATTACK_DAMAGE;
    entity->hurt_time = time.elapsed;
    entity->hurt = 0;
  }
  if (time.elapsed < entity->hurt_time + ENTITY_INVINCIBILITY_TIME_SECONDS) {

    double hurt_t =
        (time.elapsed - entity->hurt_time) / ENTITY_INVINCIBILITY_TIME_SECONDS;
    entity->animation.color = ColorLerp(RED, WHITE, hurt_t);
  }
}

void MorteGame__draw_priest_eye(MorteGame *self, Entity priest,
                                bool left_side) {
  // Eye in own coordinates.
  Vector2 independent_eye_pos = {priest.eye_texture.width / 2,
                                 priest.eye_texture.height / 2};
  // Eye in Priest coordinates.
  Vector2 relative_eye_pos = {priest.animation.frames.content[0].width / 2,
                              priest.animation.frames.content[0].height * 0.06};

  // Eye in world coordinates.
  Vector2 absolute_eye_pos =
      Vector2Add(Vector2Add(independent_eye_pos, relative_eye_pos),
                 (Vector2){priest.body.aabb.x, priest.body.aabb.y});

  float priest_direction = priest.animation.is_mirrored ? 0 : 2;
  // Translate based on eye's side.
  if (left_side) {
    // NOTE: For some reason not translating by whole number makes the eye
    // shaky...
    absolute_eye_pos.x += -12.0f + priest_direction;
  } else {
    absolute_eye_pos.x += 1.0f + priest_direction;
  }

  // Rotate the eyes to look at the cursor.
  DrawTexturePro(
      priest.eye_texture,
      (Rectangle){0, 0, priest.eye_texture.width, priest.eye_texture.height},
      // Floor()ing prevents jittering when moving the character along.
      (Rectangle){floor(absolute_eye_pos.x), absolute_eye_pos.y,
                  priest.eye_texture.width, priest.eye_texture.height},
      independent_eye_pos,
      degrees_between(absolute_eye_pos, self->user_input.cursor_position),
      WHITE);
}

void MorteGame__draw_entity(MorteGame *self, Entity entity) {
  if (entity.animation.frames.frame_count > 0) {
    Texture2D frame =
        entity.animation.frames.content[entity.animation.current_frame];
    float frame_direction = entity.animation.is_mirrored ? 1 : -1;
    Vector2 relative_center = Rectangle__relative_center(entity.body.aabb);
    Rectangle relative_pos_body =
        (Rectangle){entity.body.aabb.x + relative_center.x,
                    entity.body.aabb.y + relative_center.y,
                    entity.body.aabb.width, entity.body.aabb.height};
    DrawTexturePro(
        frame, (Rectangle){0, 0, frame.width * frame_direction, frame.height},
        relative_pos_body, relative_center, entity.rotation,
        entity.animation.color);
  }

  switch (entity.type) {
  case WALL:
    break;
  case WACKO:
    break;
  case HAND:
    break;
  case SNAKE:
    break;
  case GULL:
    break;
  case PRIEST:
    MorteGame__draw_priest_eye(self, entity, true);
    MorteGame__draw_priest_eye(self, entity, false);
    break;
  }
}

void MorteGame__draw(MorteGame *self, Time time) {
  BeginDrawing();

  ClearBackground(BACKGROUND_COLOR);

  BeginMode2D(self->camera);

  for (size_t i = 0; i < 2; i++) {
    DrawTexture(self->backgrounds[i].texture, self->backgrounds[i].position.x,
                self->backgrounds[i].position.y, WHITE);
  }

  for (size_t i = 0; i < self->entities.length; i++) {
    Entity entity = self->entities.data[i];
    MorteGame__draw_entity(self, entity);

    if (self->debug) {
      DrawText(EntityState__to_string(entity.state),
               entity.body.aabb.x + entity.body.aabb.width + 10,
               entity.body.aabb.y, 10, WHITE);

      char health_text[0 + 8] = "-0000\0";
      sprintf(health_text, "%d", (int)entity.health);
      DrawText(health_text, entity.body.aabb.x + entity.body.aabb.width + 10,
               entity.body.aabb.y + 12, 10, GREEN);

      char position_text[3 + 8] = "x: -0000\0";
      sprintf(position_text, "x: %d", (int)entity.body.aabb.x);
      DrawText(position_text, entity.body.aabb.x + entity.body.aabb.width + 10,
               entity.body.aabb.y + 24, 10, WHITE);
      sprintf(position_text, "y: %d", (int)entity.body.aabb.y);
      DrawText(position_text, entity.body.aabb.x + entity.body.aabb.width + 10,
               entity.body.aabb.y + 36, 10, WHITE);
    }
  }

  DrawTexture(self->backgrounds[2].texture, self->backgrounds[2].position.x,
              self->backgrounds[2].position.y, WHITE);

  DrawTexture(self->cursor_animation.frames
                  .content[self->cursor_animation.current_frame],
              self->user_input.cursor_position.x,
              self->user_input.cursor_position.y, WHITE);

  if (self->debug) {
    DEBUG__draw_in_world(self->debug);
  }

  EndMode2D();

  DrawTextureEx(self->ui.border, (Vector2){0}, 0, WINDOW_SCALE, WHITE);
  const float BORDER_THICKNESS = 13;
  const float HUD_MARGIN = 5;

  // Visualize decreasing health with a decline in both purity and
  // christianity.
  float t_health = (float)self->player->health / (float)PLAYER_MAX_HEALTH;
  Color cross_color = ColorLerp(GetColor(0x221111FF), RED, t_health);
  float cross_rot = (1.0 - t_health) * 180.0;

  Vector2 cross_pos =
      (Vector2){HUD_MARGIN + BORDER_THICKNESS + self->ui.cross[0].height / 2,
                HUD_MARGIN + BORDER_THICKNESS + self->ui.cross[0].height / 2};
  DrawTexturePro(self->ui.cross[0],
                 (Rectangle){
                     0,
                     0,
                     self->ui.cross[0].width,
                     self->ui.cross[0].height,
                 },
                 (Rectangle){
                     cross_pos.x * WINDOW_SCALE,
                     cross_pos.y * WINDOW_SCALE,
                     self->ui.cross[0].width * WINDOW_SCALE,
                     self->ui.cross[0].height * WINDOW_SCALE,
                 },
                 (Vector2){self->ui.cross[0].width / 2 * WINDOW_SCALE,
                           self->ui.cross[0].height / 2 * WINDOW_SCALE},
                 cross_rot, cross_color);

  DrawTexturePro(self->ui.cross[1],
                 (Rectangle){
                     0,
                     0,
                     self->ui.cross[1].width,
                     self->ui.cross[1].height,
                 },
                 (Rectangle){
                     cross_pos.x * WINDOW_SCALE,
                     cross_pos.y * WINDOW_SCALE,
                     self->ui.cross[1].width * WINDOW_SCALE,
                     self->ui.cross[1].height * WINDOW_SCALE,
                 },
                 (Vector2){self->ui.cross[1].width / 2 * WINDOW_SCALE,
                           self->ui.cross[1].height / 2 * WINDOW_SCALE +
                               self->ui.cross[0].height * 0.35},
                 cross_rot, cross_color);

  if (self->debug) {
    DrawText("DEBUG", WINDOW_WIDTH / 2 - 84, 35, 50, GREEN);

    DEBUG__draw_in_camera(self->debug);
  }

  if (self->is_paused) {
    char *text = "PAUSED";
    int font_size = 50;
    int text_width = MeasureText(text, font_size);
    DrawText(text, WINDOW_WIDTH / 2 - text_width / 2, WINDOW_HEIGHT / 2,
             font_size, RED);
  }

  if (self->is_game_over) {
    char *text = "Game Over";
    int font_size = 50;
    int text_width = MeasureText(text, font_size);
    DrawText(text, WINDOW_WIDTH / 2 - text_width / 2, WINDOW_HEIGHT / 2,
             font_size, RED);
  }

  EndDrawing();
}

enum GameStatus {
  GAME_DO_RUN,
  GAME_DO_PAUSE,
  GAME_DO_END,
  GAME_DO_RESET,
  GAME_DO_DEBUG,
};

/* User control updates related to game state (i.e., not player character
 * controls).
 *
 * Returns true if the game loop should continue to the end of this frame
 * and false if not.
 */
enum GameStatus MorteGame__process_meta_input(MorteGame *self,
                                              DEBUG *debug_instance,
                                              Time time) {
  if (self->debug) {
    self->debug->pause_game_after_this_frame = false;
    self->constants.player_walk_speed = 500.0;

    self->camera.zoom += ((float)GetMouseWheelMove() * 0.05f);

    // Enemy spawn control.
    for (size_t i = WACKO + 1; i <= GULL; i++) {
      if (IsKeyPressed(KEY_ZERO + i - WACKO)) {
        MorteGame__spawn_entity(self, i, time);
      }
    }

    if (IsKeyPressed(KEY_N) || IsKeyPressedRepeat(KEY_N)) {
      self->is_paused = false;
      self->debug->pause_game_after_this_frame = true;
    }
    if (IsKeyPressed(KEY_MINUS)) { // PLUS.
      self->camera.zoom += 0.5;
    }
    if (IsKeyPressed(KEY_SLASH)) { // MINUS.
      self->camera.zoom -= 0.5;
    }

  } else {
    self->constants = DEFAULT_MORTE_GAME_CONSTANTS;
  }

  if (IsKeyPressed(KEY_R)) {
    return GAME_DO_RESET;
  }

  if (IsKeyDown(KEY_LEFT_CONTROL)) {
    if (IsKeyPressed(KEY_D)) {
      return GAME_DO_DEBUG;
    }
  }

  if (IsKeyPressed(KEY_P)) {
    self->is_paused = !self->is_paused;
  }

  if (self->is_paused) {
    return GAME_DO_PAUSE;
  }

  if (self->is_game_over) {
    return GAME_DO_END;
  }

  return GAME_DO_RUN;
}

/* Perform game logic updates. */
void MorteGame__update(MorteGame *self, Time time) {
  if (self->debug) {
    int fps = 1.0f / time.delta;
    DEBUG__draw_labelled_int(self->debug, 3, StrSlice__from("FPS"), fps);
  }

  MorteGame__update_user_input(self);

  for (size_t i = 0; i < self->entities.length; i++) {
    MorteGame__behave_entity(self, i, time);
  }

  int DEBUG_entity_types[STUB];
  for (size_t i = 0; i < STUB; i++) {
    DEBUG_entity_types[i] = 0;
  }

  // Integrate movement.
  for (size_t i = 0; i < self->entities.length; i++) {
    Entity *entity = &self->entities.data[i];
    PhysicsBody *body = &entity->body;

    // Semi-implicit Euler integration (velocity _before_ position).
    body->velocity.x += body->impulse.x * time.delta;
    body->velocity.y += body->impulse.y * time.delta;
    body->aabb.x += body->velocity.x * time.delta;
    body->aabb.y += body->velocity.y * time.delta;

    // NOTE: Reset impulses for next frame.
    body->impulse = (Vector2){0};

    if (self->debug) {
      // Debug the physics body movement result.
      DEBUG__draw_rectangle(self->debug, body->aabb, MAGENTA);

      float vl = Vector2Length(body->velocity);
      if (vl > 0) {
        DEBUG__draw_direction(self->debug, body->aabb.x + body->aabb.width / 2,
                              body->aabb.y + body->aabb.height / 2,
                              body->velocity.x / vl, body->velocity.y / vl, vl,
                              GREEN);
      }

      if (entity->state != REMOVED) {
        DEBUG_entity_types[entity->type]++;
      }
    }
  }

  if (self->debug) {
    // Debug the amounts of different live entities.
    int total = 0;
    for (size_t i = 0; i < STUB; i++) {
      int count = DEBUG_entity_types[i];
      DEBUG__draw_labelled_int(self->debug, 3,
                               StrSlice__from(EntityType__to_string(i)), count);
      total += count;
    }
    DEBUG__draw_labelled_int(self->debug, 3, StrSlice__from("TOTAL"), total);
  }

  // The collisions check and resolve is done separately in bulks to avoid
  // movement between collisions (i.e., in the same frame X collides with Y
  // and immediately moves out of the way, but then Z does not detect
  // collision with the now moved X).
  MorteGame__collisions(self, time);

  for (size_t i = 0; i < self->collisions.length; i++) {
    MorteGame__resolve_collision(self, self->collisions.data[i], time);
  }

  MorteGame__focus_view_on(self, self->player->body.aabb);

  // Update parallax according to updated camera target position.
  float relative_level_offset_x = self->camera.target.x / LEVEL_WIDTH;
  for (size_t i = 0; i < 2; i++) {
    float magic_alignment_factor =
        (double)LEVEL_WIDTH /
        (2.0 * LEVEL_WIDTH - self->backgrounds[i].texture.width);
    self->backgrounds[i].position.x =
        // Follow camera.
        self->camera.target.x -
        self->backgrounds[i].texture.width / 2.0f
        // Offset relative to own size.
        + self->backgrounds[i].texture.width *
              relative_level_offset_x
              // Align the far-ends of the images with each other.
              * magic_alignment_factor
              // Move opposite to camera travel direction.
              * -1.0f;
  }

  for (int i = 0; i < self->entities.length; i++) {
    Animation__update(&self->entities.data[i].animation, time);
  }

  Animation__update(&self->cursor_animation, time);

  // Update entities and references regarding any "null" ones in the
  // collections.
  for (size_t i = 0; i < self->entities.length;) {
    if (self->entities.data[i].state == REMOVED) {
      MorteGame__remove_entity(self, i);
    } else {
      i++;
    }
  }
}

int main(void) {
  InitWindow(WINDOW_WIDTH, WINDOW_HEIGHT,
             "Morte Mysteria dom Domine dem Daemonium");

  SetTargetFPS(60);
  DisableCursor();

  // DEBUG is a singleton and thus needs to be separated from game
  // (dependency injection).
  DEBUG debug_instance = {
      .draw_queue = NEW_T_ARRAY(DEBUG_visualArray, DEBUG_visual, 256),
      .pause_game_after_this_frame = false,
      .ui_column_rows = {0},
  };

  Time time = {.delta = GetFrameTime(), .elapsed = GetTime()};
  MorteGame game = MorteGame__reset(NULL, &debug_instance, time);

  while (!WindowShouldClose()) {
    time = (Time){.delta = GetFrameTime(), .elapsed = GetTime()};

    switch (MorteGame__process_meta_input(&game, &debug_instance, time)) {
    case GAME_DO_DEBUG:
      if (game.debug) {
        game.debug = NULL;
      } else {
        game.debug = &debug_instance;
      }
      // Fall to game state update.

    case GAME_DO_RUN:
      // Refresh debug drawing ready for this next frame frame.
      if (game.debug) {
        DEBUG__reset(game.debug);
      }

      MorteGame__update(&game, time);
      // Fall to draw.

    case GAME_DO_END:
      // TODO: Add some game over -animation?
    case GAME_DO_PAUSE:
      // Skip game logic updates.
      MorteGame__draw(&game, time);
      if (game.debug && game.debug->pause_game_after_this_frame) {
        game.is_paused = true;
      }
      break;

    case GAME_DO_RESET:
      // Start the game loop from the beginning.
      MorteGame__reset(&game, &debug_instance, time);
      // FIXME? For some reason the (keyboard) input presses stays "on" if a
      // drawing cycle is not completed.
      // Draw nothing so as not to flash the uninitialized scene in between.
      BeginDrawing();
      EndDrawing();
      break;
    }
  }

  // De-Initialization.
  // ---------------------------------------------------------------------------
  // XXX: NOTE That textures need to be unloaded before closing window.
  MorteGame__free(&game);
  // De-initialize DEBUG separately just like it was created separately.
  DEBUG__free(&debug_instance);

  CloseWindow();
  // ---------------------------------------------------------------------------

  return 0;
}
