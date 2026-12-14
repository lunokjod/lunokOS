// **The 3D view, a control of the system** (1.1.83): this is the part that draws. A model of the disk, a turn, a camera and two
// inks come in, and what comes out is the canvas of the control with the faces of the model in their paper and their ink — the same
// picture a page was composing in Lua, one block at a time, through the bridge (docs/30, docs/90).
//
// **The model is kept in the memory that is not the heap**: a face of 96 by 96 is four and a half kilobytes of nibbles and the
// textures of a model are read once, not once per frame of a finger (docs/75).
#include "board/identity.h"

// **This part lives beside the glass and not everywhere**: the drawing is a canvas, and a board with no page has no canvas to draw
// on — the same rule `mapview.cpp` and `ui.cpp` follow (docs/30, docs/50).
#if LUNOK_GLASS

#include "kernel/view3d.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "kernel/log.h"
#include "kernel/ui.h"
#include "kernel/vfs.h"
#include "pal/pal.h"

namespace kernel {
namespace view3d {
namespace {

// **The model fits 80 per cent of the shorter side of the canvas** when the zoom is one: a judge of the fit that does not depend on
// the units the model was written in, which is what lets a die of two units and a model of two hundred fill the same page (docs/30).
const double kFit = 0.4;
// The camera keeps a margin in front of the model, so a vertex that reaches the glass is still projected and not divided by zero.
const double kLeastDepth = 0.05;

const uint8_t kMostCorners = 4;  // a face of the format is a triangle or a quad
const uint8_t kMostModels = 4;   // the models that can be held at once, one per control that has one

struct Corner {
  uint16_t vertex;
  uint16_t uv;
};

struct Face {
  uint16_t first;    // the first of its corners, which are consecutive
  uint16_t count;    // three or four
  int16_t texture;   // the index of its texture, or -1
};

struct Texture {
  uint16_t w;
  uint16_t h;
  uint16_t stride;       // bytes of a row: two pixels a byte
  const uint8_t* data;   // the pixels, without the header
};

struct Mesh {
  int16_t slot;
  uint16_t generation;
  char path[96];
  double radius;      // the furthest vertex from the middle, which is what the fit and the camera are measured in
  uint16_t vertices;
  uint16_t texcoords;
  uint16_t corners;
  uint16_t faces;
  uint16_t textures;
  const double* v;    // three numbers a vertex
  const double* t;    // two numbers a coordinate
  const Corner* c;
  const Face* f;
  const Texture* tex;
  void* block;
  bool failed;   // the load said no: the reason is in the log and the next draw does not ask again
};

Mesh g_meshes[kMostModels];

// **The scratch of the reading and of the order of the faces lives in the memory that is not the heap** (1.1.83, and it is the same
// lesson the map's street taught): eight kilobytes of a text and the order of two hundred faces are ten kilobytes of `.bss`, and the
// Paper's DRAM is a board whose `.bss` is full to the byte —the first build of this file did not link for 5 208 bytes over—. It is
// asked for the first time a model is read and it is the system's, not a page's (docs/75).
struct Scratch {
  char text[kMostText];         // the text of the model and, one at a time, the pixels of a texture
  uint16_t order[kMostFaces];   // the faces in the order they are painted, the furthest first
  float depth[kMostFaces];
};

Scratch* g_scratch = nullptr;

Scratch* the_scratch() {
  if (g_scratch == nullptr) {
    pal::MemoryTag who_asks(pal::kMemoryUi);
    g_scratch = static_cast<Scratch*>(pal::extra_memory().allocate(sizeof(Scratch), true));
  }
  return g_scratch;
}

// ------------------------------------------------------------------ the text of the model

struct Corner1 {
  uint16_t vertex;
  uint16_t uv;
};

// The word at `p`, without the spaces before it, and where it ends. A `#` ends the line: a comment is allowed where a person writes
// the model, and what is after it is not read.
const char* word(const char* p, char* out, size_t cap) {
  while (*p == ' ' || *p == '\t' || *p == '\r') ++p;
  size_t n = 0;
  while (*p != '\0' && *p != ' ' && *p != '\t' && *p != '\r' && *p != '\n' && *p != '#') {
    if (n + 1 < cap) out[n++] = *p;
    ++p;
  }
  out[n] = '\0';
  return p;
}

const char* end_of_line(const char* p) {
  while (*p != '\0' && *p != '\n') ++p;
  return (*p == '\n') ? p + 1 : p;
}

bool number(const char* text, double& out) {
  if (*text == '\0') return false;
  char* end = nullptr;
  const double value = strtod(text, &end);
  if (end == text) return false;
  out = value;
  return true;
}

// **A corner of a face is `3` or `3/2`**: the vertex and, when it is there, the texture coordinate; a corner without one takes the
// first of the model, which is enough for a face painted with the plain colour of its edges (docs/30).
bool corner_of(const char* text, Corner1& out) {
  char* end = nullptr;
  const long vertex = strtol(text, &end, 10);
  if (end == text || vertex < 1 || vertex > 65535) return false;
  out.vertex = static_cast<uint16_t>(vertex - 1);
  out.uv = 0;
  if (*end == '/') {
    const char* at = end + 1;
    const long uv = strtol(at, &end, 10);
    if (end == at || uv < 1 || uv > 65535) return false;
    out.uv = static_cast<uint16_t>(uv - 1);
  }
  return true;
}

// **A texture of the sample is a nibble a pixel**, and the ink of the model is the black of it: the glass has two inks and a texture
// mapped to greys would be a picture the `du` pass throws away (docs/30, docs/93).
uint8_t texel(const Texture& tex, double u, double v) {
  if (tex.data == nullptr || tex.w == 0 || tex.h == 0) return 15;
  int x = static_cast<int>(u * tex.w);
  int y = static_cast<int>(v * tex.h);
  if (x < 0) x = 0;
  if (y < 0) y = 0;
  if (x >= tex.w) x = tex.w - 1;
  if (y >= tex.h) y = tex.h - 1;
  const uint8_t byte = tex.data[y * tex.stride + (x >> 1)];
  return (x & 1) ? static_cast<uint8_t>(byte & 0x0f) : static_cast<uint8_t>(byte >> 4);
}

// The model's folder and a name of a texture, which is what a `f face1.ics` says: a name that starts with a slash is a path of the
// volume and is taken as it comes (docs/30, docs/70).
void beside_the_model(const char* model, const char* name, char* out, size_t cap) {
  if (name[0] == '/') {
    snprintf(out, cap, "%s", name);
    return;
  }
  const char* slash = strrchr(model, '/');
  if (slash == nullptr) {
    snprintf(out, cap, "%s", name);
    return;
  }
  const size_t folder = static_cast<size_t>(slash - model + 1);
  if (folder >= cap) {
    snprintf(out, cap, "%s", name);
    return;
  }
  memcpy(out, model, folder);
  out[folder] = '\0';
  strncat(out, name, cap - folder - 1);
}

// ------------------------------------------------------------------ the model of a control

void release(Mesh& mesh) {
  if (mesh.block != nullptr) {
    pal::extra_memory().release(mesh.block);
    mesh.block = nullptr;
  }
  mesh.slot = -1;
  mesh.failed = false;
  mesh.generation = 0;
  mesh.path[0] = '\0';
  mesh.v = nullptr;
  mesh.t = nullptr;
  mesh.c = nullptr;
  mesh.f = nullptr;
  mesh.tex = nullptr;
  mesh.vertices = 0;
  mesh.texcoords = 0;
  mesh.corners = 0;
  mesh.faces = 0;
  mesh.textures = 0;
  mesh.radius = 1;
}

// **A model that did not load is said once and not once per frame**: the entry keeps the slot and the path it tried, and a draw
// that finds it answers "no" without reading the card again (docs/30, docs/70).
bool refused(Mesh& mesh, const char* why) {
  mesh.failed = true;
  log_printf(pal::kLogWarn, "VIEW3D", "the model was refused: %s", why);
  return false;
}

// **The size of a texture is the header's**, and the header is eight bytes: `ICS1`, the width and the height as two words of the
// glass's own order (docs/30).
bool texture_size(const char* path, uint16_t& w, uint16_t& h, uint32_t& bytes) {
  char header[8];
  size_t got = 0;
  if (!vfs::read_file(path, header, sizeof(header), got) || got != sizeof(header)) return false;
  if (memcmp(header, "ICS1", 4) != 0) return false;
  w = static_cast<uint16_t>(static_cast<uint8_t>(header[4]) + static_cast<uint8_t>(header[5]) * 256);
  h = static_cast<uint16_t>(static_cast<uint8_t>(header[6]) + static_cast<uint8_t>(header[7]) * 256);
  if (w < 2 || h < 1) return false;
  bytes = 8u + static_cast<uint32_t>(w / 2) * h;
  return true;
}

// **The model is read twice**: once to know how much memory it asks for and once to fill it. It is how a block of one size and not a
// list of blocks is asked for, which is what the books of the memory want to see (docs/75).
Mesh* load_mesh(int16_t slot, const char* path) {
  Mesh* mesh = nullptr;
  for (uint8_t i = 0; i < kMostModels; ++i) {
    if (g_meshes[i].slot < 0) {
      if (mesh == nullptr) mesh = &g_meshes[i];
      continue;
    }
    if (g_meshes[i].slot == slot) {
      if (strcmp(g_meshes[i].path, path) == 0 && g_meshes[i].generation == ui::generation_of(slot)) return &g_meshes[i];
      release(g_meshes[i]);
      mesh = &g_meshes[i];
    }
  }
  if (mesh == nullptr) {
    // Every slot has a model: the first one is let go, which is a viewer of models that opens five and the fifth is the one that
    // pays (docs/75).
    mesh = &g_meshes[0];
  }
  release(*mesh);
  if (path == nullptr || path[0] == '\0') return nullptr;
  // **The entry knows what it tried from this line on**: a load that says no is remembered with the slot, the path and the
  // generation of the control, so the draw that comes after answers "no" without reading the card again (docs/30, docs/70).
  mesh->slot = slot;
  mesh->generation = ui::generation_of(slot);
  snprintf(mesh->path, sizeof(mesh->path), "%s", path);

  Scratch* scratch = the_scratch();
  if (scratch == nullptr) {
    refused(*mesh, "there is no memory for the reading of the model");
    return nullptr;
  }
  size_t length = 0;
  if (!vfs::read_file(path, scratch->text, sizeof(scratch->text) - 1, length)) {
    refused(*mesh, "the file of the model is not there");
    return nullptr;
  }
  if (length == 0 || length >= sizeof(scratch->text) - 1) {
    refused(*mesh, "the file of the model is too big");
    return nullptr;
  }
  scratch->text[length] = '\0';

  // ---- the first pass: what the model asks for

  uint16_t vertices = 0;
  uint16_t texcoords = 0;
  uint16_t faces = 0;
  uint16_t corners = 0;
  uint8_t textures = 0;
  char names[kMostTextures][72];
  char token[80];
  char name[72];
  bool first = true;
  for (const char* line = scratch->text; *line != '\0'; line = end_of_line(line)) {
    const char* p = word(line, token, sizeof(token));
    if (token[0] == '\0') continue;
    if (first) {
      if (strcmp(token, "V3D1") != 0) {
        refused(*mesh, "the file is not a V3D1");
        return nullptr;
      }
      first = false;
      continue;
    }
    if (strcmp(token, "v") == 0) {
      if (vertices >= kMostVertices) {
        refused(*mesh, "too many vertices");
        return nullptr;
      }
      ++vertices;
    } else if (strcmp(token, "t") == 0) {
      if (texcoords >= kMostTexcoords) {
        refused(*mesh, "too many texture coordinates");
        return nullptr;
      }
      ++texcoords;
    } else if (strcmp(token, "f") == 0) {
      if (faces >= kMostFaces) {
        refused(*mesh, "too many faces");
        return nullptr;
      }
      p = word(p, name, sizeof(name));
      if (name[0] == '\0') {
        refused(*mesh, "a face with no texture");
        return nullptr;
      }
      if (name[0] != '-') {
        bool known = false;
        for (uint8_t i = 0; i < textures; ++i) {
          if (strcmp(names[i], name) == 0) known = true;
        }
        if (!known) {
          if (textures >= kMostTextures) {
            refused(*mesh, "too many textures");
            return nullptr;
          }
          snprintf(names[textures], sizeof(names[textures]), "%s", name);
          ++textures;
        }
      }
      uint16_t count = 0;
      for (;;) {
        p = word(p, token, sizeof(token));
        if (token[0] == '\0') break;
        Corner1 corner;
        if (!corner_of(token, corner)) {
          refused(*mesh, "a corner of a face is not a vertex");
          return nullptr;
        }
        if (++count > kMostCorners) {
          refused(*mesh, "a face has more than four corners");
          return nullptr;
        }
      }
      if (count < 3) {
        refused(*mesh, "a face with fewer than three corners");
        return nullptr;
      }
      corners = static_cast<uint16_t>(corners + count);
      ++faces;
    }
    first = false;
  }
  if (first || vertices == 0 || faces == 0) {
    refused(*mesh, "the model has nothing in it");
    return nullptr;
  }
  if (texcoords == 0) texcoords = 1;  // a model with no coordinate is legal and takes the first one

  // ---- how big the textures are, so the block is asked for once

  char beside[128];
  uint32_t texture_bytes = 0;
  for (uint8_t i = 0; i < textures; ++i) {
    beside_the_model(path, names[i], beside, sizeof(beside));
    uint16_t w = 0;
    uint16_t h = 0;
    uint32_t bytes = 0;
    if (!texture_size(beside, w, h, bytes)) {
      refused(*mesh, "a texture of the model is not there or is not an ICS1");
      return nullptr;
    }
    texture_bytes += bytes;  // the whole file: the head is read beside the pixels and not kept apart
  }

  const size_t vertex_bytes = static_cast<size_t>(vertices) * 3 * sizeof(double);
  const size_t texcoord_bytes = static_cast<size_t>(texcoords) * 2 * sizeof(double);
  const size_t corner_bytes = static_cast<size_t>(corners) * sizeof(Corner);
  const size_t face_bytes = static_cast<size_t>(faces) * sizeof(Face);
  const size_t texture_meta = static_cast<size_t>(textures) * sizeof(Texture);
  // **The table of textures is aligned**: a model with an odd number of faces —the one face of a card— leaves the end
  // of the faces two bytes off a pointer boundary, and the pointers of the textures must follow their own.
  const size_t texture_at = (vertex_bytes + texcoord_bytes + corner_bytes + face_bytes + alignof(Texture) - 1u) &
                            ~(static_cast<size_t>(alignof(Texture)) - 1u);
  const size_t total = texture_at + texture_meta + texture_bytes;

  void* block = nullptr;
  {
    pal::MemoryTag who_asks(pal::kMemoryUi);
    block = pal::extra_memory().allocate(total, true);
  }
  if (block == nullptr) {
    refused(*mesh, "there is no memory for the model");
    return nullptr;
  }
  uint8_t* at = static_cast<uint8_t*>(block);
  double* v = reinterpret_cast<double*>(at);
  at += vertex_bytes;
  double* t = reinterpret_cast<double*>(at);
  at += texcoord_bytes;
  Corner* c = reinterpret_cast<Corner*>(at);
  at += corner_bytes;
  Face* f = reinterpret_cast<Face*>(at);
  at = static_cast<uint8_t*>(block) + texture_at;
  Texture* tex = reinterpret_cast<Texture*>(at);
  at += texture_meta;
  uint8_t* pixels = at;

  // ---- the second pass: the model itself

  uint16_t v_at = 0;
  uint16_t t_at = 0;
  uint16_t c_at = 0;
  uint16_t f_at = 0;
  double radius = 0;
  for (const char* line = scratch->text; *line != '\0'; line = end_of_line(line)) {
    const char* p = word(line, token, sizeof(token));
    if (strcmp(token, "V3D1") == 0) continue;
    if (strcmp(token, "v") == 0) {
      double x = 0;
      double y = 0;
      double z = 0;
      p = word(p, token, sizeof(token));
      const bool ok = number(token, x);
      p = word(p, token, sizeof(token));
      const bool ok2 = number(token, y);
      p = word(p, token, sizeof(token));
      const bool ok3 = number(token, z);
      if (!ok || !ok2 || !ok3 || v_at >= vertices) break;
      v[v_at * 3 + 0] = x;
      v[v_at * 3 + 1] = y;
      v[v_at * 3 + 2] = z;
      ++v_at;
      const double length = sqrt(x * x + y * y + z * z);
      if (length > radius) radius = length;
    } else if (strcmp(token, "t") == 0) {
      double u = 0;
      double w = 0;
      p = word(p, token, sizeof(token));
      const bool ok = number(token, u);
      p = word(p, token, sizeof(token));
      const bool ok2 = number(token, w);
      if (!ok || !ok2 || t_at >= texcoords) break;
      t[t_at * 2 + 0] = u;
      t[t_at * 2 + 1] = w;
      ++t_at;
    } else if (strcmp(token, "f") == 0) {
      p = word(p, name, sizeof(name));
      int16_t which = -1;
      if (name[0] != '-') {
        for (uint8_t i = 0; i < textures; ++i) {
          if (strcmp(names[i], name) == 0) which = static_cast<int16_t>(i);
        }
      }
      if (f_at >= faces) break;
      Face& face = f[f_at];
      face.first = c_at;
      face.count = 0;
      face.texture = which;
      for (;;) {
        p = word(p, token, sizeof(token));
        if (token[0] == '\0') break;
        Corner1 corner;
        if (!corner_of(token, corner)) break;
        if (corner.uv >= texcoords) corner.uv = 0;
        if (corner.vertex >= vertices) corner.vertex = 0;
        c[c_at].vertex = corner.vertex;
        c[c_at].uv = corner.uv;
        ++c_at;
        ++face.count;
      }
      ++f_at;
    }
  }

  // ---- the pixels of the textures, in the same block

  uint32_t pixels_at = 0;
  for (uint8_t i = 0; i < textures; ++i) {
    beside_the_model(path, names[i], beside, sizeof(beside));
    uint16_t w = 0;
    uint16_t h = 0;
    uint32_t bytes = 0;
    if (!texture_size(beside, w, h, bytes)) continue;
    size_t got = 0;
    // **The pixels of a texture are read straight into the block and not through the scratch** (1.1.88): the scratch is the
    // model's text, eight kilobytes (docs/75), and a face of a card is one hundred and forty — a texture that went through it
    // was refused for not being read, and nothing said that the file was too big for the room it was read in. The head of
    // eight bytes comes in with them and the sample starts after it.
    uint8_t* into = pixels + pixels_at;
    if (!vfs::read_file(beside, reinterpret_cast<char*>(into), bytes, got) || got < bytes) {
      refused(*mesh, "a texture of the model was not read");
      pal::extra_memory().release(block);
      return nullptr;
    }
    tex[i].w = w;
    tex[i].h = h;
    tex[i].stride = static_cast<uint16_t>(w / 2);
    tex[i].data = into + 8;
    pixels_at += bytes;
  }

  mesh->radius = (radius > 0) ? radius : 1;
  mesh->vertices = vertices;
  mesh->texcoords = texcoords;
  mesh->corners = corners;
  mesh->faces = faces;
  mesh->textures = textures;
  mesh->v = v;
  mesh->t = t;
  mesh->c = c;
  mesh->f = f;
  mesh->tex = tex;
  mesh->block = block;
  log_printf(pal::kLogInfo, "VIEW3D", "model %s: %u v, %u f, %u tex, %u B", path, static_cast<unsigned>(vertices),
             static_cast<unsigned>(faces), static_cast<unsigned>(textures), static_cast<unsigned>(total));
  return mesh;
}

Mesh* the_mesh(int16_t slot, const char* path) {
  const uint16_t generation = ui::generation_of(slot);
  for (uint8_t i = 0; i < kMostModels; ++i) {
    if (g_meshes[i].slot != slot) continue;
    if (path != nullptr && strcmp(g_meshes[i].path, path) == 0 && g_meshes[i].generation == generation) {
      return g_meshes[i].failed ? nullptr : &g_meshes[i];
    }
    release(g_meshes[i]);
  }
  if (path == nullptr || path[0] == '\0') return nullptr;
  return load_mesh(slot, path);
}

// ------------------------------------------------------------------ the picture

struct At {
  double x;
  double y;
  double z;
};

struct Camera {
  double scale;     // pixels a unit of the model at the middle
  double distance;  // the camera's distance in units, or 0 for no perspective
  double cx;
  double cy;
  int32_t width;
  int32_t height;
};

// The picture's own limit: a projected point that goes far away is cut to this, so the integers of the primitives never wrap
// (docs/30, docs/90).
const double kMostAway = 8000;

double kept(double value) {
  if (!isfinite(value)) return 0;
  if (value > kMostAway) return kMostAway;
  if (value < -kMostAway) return -kMostAway;
  return value;
}

void project(const Camera& camera, const double* m, const double* p, At& out) {
  const double x = m[0] * p[0] + m[1] * p[1] + m[2] * p[2];
  const double y = m[3] * p[0] + m[4] * p[1] + m[5] * p[2];
  const double z = m[6] * p[0] + m[7] * p[1] + m[8] * p[2];
  double scale = camera.scale;
  if (camera.distance > 0) {
    double depth = camera.distance - z;
    const double least = camera.distance * kLeastDepth;
    if (depth < least) depth = least;
    scale = camera.scale * camera.distance / depth;
  }
  out.x = kept(camera.cx + x * scale);
  out.y = kept(camera.cy - y * scale);
  out.z = z;
}

void fill(int16_t slot, const Camera& camera, int32_t x, int32_t y, int32_t w, int32_t h, uint8_t level,
          const char* mode) {
  if (w <= 0 || h <= 0) return;
  if (x >= camera.width || y >= camera.height) return;
  if (x + w <= 0 || y + h <= 0) return;
  if (x < 0) {
    w += x;
    x = 0;
  }
  if (y < 0) {
    h += y;
    y = 0;
  }
  if (x + w > camera.width) w = camera.width - x;
  if (y + h > camera.height) h = camera.height - y;
  if (w <= 0 || h <= 0) return;
  ui::canvas_fill_rect(slot, static_cast<uint16_t>(x), static_cast<uint16_t>(y), static_cast<uint16_t>(w),
                       static_cast<uint16_t>(h), level, mode);
}

// **The paper of a face**, a row at a time: a face of the model is convex, so a row crosses it once and the row is one rectangle of
// the canvas and not a pixel a call (docs/30).
void paper_of(int16_t slot, const Camera& camera, const At* points, uint16_t count, uint8_t level, const char* mode) {
  double top = points[0].y;
  double bottom = points[0].y;
  for (uint16_t i = 1; i < count; ++i) {
    if (points[i].y < top) top = points[i].y;
    if (points[i].y > bottom) bottom = points[i].y;
  }
  int32_t y0 = static_cast<int32_t>(floor(top));
  int32_t y1 = static_cast<int32_t>(ceil(bottom));
  if (y0 < 0) y0 = 0;
  if (y1 > camera.height) y1 = camera.height;
  for (int32_t y = y0; y < y1; ++y) {
    const double middle = y + 0.5;
    double left = 1e30;
    double right = -1e30;
    for (uint16_t i = 0; i < count; ++i) {
      const At& a = points[i];
      const At& b = points[(i + 1) % count];
      if ((a.y <= middle) == (b.y <= middle)) continue;
      const double x = a.x + (middle - a.y) * (b.x - a.x) / (b.y - a.y);
      if (x < left) left = x;
      if (x > right) right = x;
    }
    if (right <= left) continue;
    const int32_t from = static_cast<int32_t>(floor(left + 0.5));
    const int32_t to = static_cast<int32_t>(floor(right + 0.5));
    fill(slot, camera, from, y, to - from, 1, level, mode);
  }
}

// **Where on the texture a point of the screen falls**: the face of the model is a plane and the projection is mild, so the quad is
// two affine triangles and the barycentric coordinates of the point give the coordinate of the texture (docs/30).
bool texture_at(double px, double py, const At& a, const At& b, const At& c, const double* ta, const double* tb, const double* tc,
                double& u, double& v) {
  const double d = (b.y - c.y) * (a.x - c.x) + (c.x - b.x) * (a.y - c.y);
  if (fabs(d) < 1e-9) return false;
  const double wa = ((b.y - c.y) * (px - c.x) + (c.x - b.x) * (py - c.y)) / d;
  const double wb = ((c.y - a.y) * (px - c.x) + (a.x - c.x) * (py - c.y)) / d;
  const double wc = 1 - wa - wb;
  if (wa < -0.002 || wb < -0.002 || wc < -0.002) return false;
  u = wa * ta[0] + wb * tb[0] + wc * tc[0];
  v = wa * ta[1] + wb * tb[1] + wc * tc[1];
  return true;
}

// **The ink of the texture of a face**, a block at a time: the paper of the face is already there, so a sample that is paper costs
// nothing and only the ink is put down. That is what makes a two-ink texture the natural picture of this glass (docs/30, docs/93).
void ink_of(int16_t slot, const Camera& camera, const Mesh& mesh, const Face& face, const At* points, uint16_t block,
            uint8_t level, const char* mode) {
  if (face.texture < 0 || face.count < 3) return;
  const Texture& texture = mesh.tex[face.texture];
  if (texture.data == nullptr) return;
  if (block < 1) block = 1;
  double x0 = points[0].x;
  double x1 = points[0].x;
  double y0 = points[0].y;
  double y1 = points[0].y;
  for (uint16_t i = 1; i < face.count; ++i) {
    if (points[i].x < x0) x0 = points[i].x;
    if (points[i].x > x1) x1 = points[i].x;
    if (points[i].y < y0) y0 = points[i].y;
    if (points[i].y > y1) y1 = points[i].y;
  }
  int32_t bx0 = static_cast<int32_t>(floor(x0 / block)) * block;
  int32_t by0 = static_cast<int32_t>(floor(y0 / block)) * block;
  const int32_t bx1 = static_cast<int32_t>(ceil(x1));
  const int32_t by1 = static_cast<int32_t>(ceil(y1));
  if (bx0 < 0) bx0 = 0;
  if (by0 < 0) by0 = 0;
  const double* ta = mesh.t + mesh.c[face.first + 0].uv * 2;
  const double* tb = mesh.t + mesh.c[face.first + 1].uv * 2;
  const double* tc = mesh.t + mesh.c[face.first + 2].uv * 2;
  const double* td = (face.count > 3) ? mesh.t + mesh.c[face.first + 3].uv * 2 : nullptr;
  for (int32_t by = by0; by < by1; by += block) {
    const double py = by + block * 0.5;
    for (int32_t bx = bx0; bx < bx1; bx += block) {
      const double px = bx + block * 0.5;
      double u = 0;
      double v = 0;
      bool inside = texture_at(px, py, points[0], points[1], points[2], ta, tb, tc, u, v);
      if (!inside && td != nullptr) {
        inside = texture_at(px, py, points[0], points[2], points[3], ta, tc, td, u, v);
      }
      if (!inside) continue;
      if (texel(texture, u, v) > level) continue;
      fill(slot, camera, bx, by, block, block, level, mode);
    }
  }
}

void edges_of(int16_t slot, const Face& face, const At* points, uint8_t level, const char* mode) {
  for (uint16_t i = 0; i < face.count; ++i) {
    const At& a = points[i];
    const At& b = points[(i + 1) % face.count];
    ui::canvas_line(slot, static_cast<int16_t>(a.x), static_cast<int16_t>(a.y), static_cast<int16_t>(b.x),
                    static_cast<int16_t>(b.y), level, mode);
  }
}

}  // namespace

bool draw(int16_t slot, const View& view, const char* mode) {
  const ui::Canvas* canvas = ui::at(slot);
  if (canvas == nullptr || canvas->width == 0 || canvas->height == 0) return false;
  Mesh* mesh = the_mesh(slot, view.model);
  if (mesh == nullptr) return false;

  Camera camera;
  camera.width = canvas->width;
  camera.height = canvas->height;
  const double side = (canvas->width < canvas->height) ? canvas->width : canvas->height;
  camera.scale = view.zoom * kFit * side / mesh->radius;
  camera.distance = (view.camera > 0) ? view.camera * mesh->radius : 0;
  camera.cx = canvas->width * 0.5 + view.shift_x;
  camera.cy = canvas->height * 0.5 + view.shift_y;

  // **The whole canvas is paper before anything is drawn**: the die falls smaller to the floor and what it was before has to go, and
  // a control that only painted over what changed would keep the ghost of the frame before (docs/30, docs/50).
  ui::canvas_clear(slot, view.paper, mode);

  Scratch* scratch = the_scratch();
  if (scratch == nullptr) return false;

  // The faces from the furthest to the nearest, so a front face covers the one behind it.
  const double* m = view.rotation;
  uint16_t order = 0;
  for (uint16_t i = 0; i < mesh->faces; ++i) {
    const Face& face = mesh->f[i];
    double z = 0;
    for (uint16_t k = 0; k < face.count; ++k) {
      const double* p = mesh->v + mesh->c[face.first + k].vertex * 3;
      z += m[6] * p[0] + m[7] * p[1] + m[8] * p[2];
    }
    scratch->depth[i] = static_cast<float>(z / face.count);
    scratch->order[i] = i;
    ++order;
  }
  for (uint16_t i = 1; i < order; ++i) {
    const uint16_t face = scratch->order[i];
    const float depth = scratch->depth[face];
    uint16_t j = i;
    while (j > 0 && scratch->depth[scratch->order[j - 1]] > depth) {
      scratch->order[j] = scratch->order[j - 1];
      --j;
    }
    scratch->order[j] = face;
  }

  for (uint16_t i = 0; i < order; ++i) {
    const Face& face = mesh->f[scratch->order[i]];
    At points[kMostCorners];
    for (uint16_t k = 0; k < face.count; ++k) {
      project(camera, m, mesh->v + mesh->c[face.first + k].vertex * 3, points[k]);
    }
    paper_of(slot, camera, points, face.count, view.paper, mode);
    ink_of(slot, camera, *mesh, face, points, view.block, view.ink, mode);
    if (view.edges) edges_of(slot, face, points, view.ink, mode);
  }
  return true;
}

bool load(int16_t slot, const char* path, Info& info) {
  Mesh* mesh = the_mesh(slot, path);
  if (mesh == nullptr) {
    info.vertices = 0;
    info.faces = 0;
    info.textures = 0;
    info.error = "the model could not be loaded";
    return false;
  }
  info.vertices = mesh->vertices;
  info.faces = mesh->faces;
  info.textures = mesh->textures;
  info.error = nullptr;
  return true;
}

void forget(int16_t slot) {
  for (uint8_t i = 0; i < kMostModels; ++i) {
    if (g_meshes[i].slot == slot) release(g_meshes[i]);
  }
}

}  // namespace view3d
}  // namespace kernel

#endif  // LUNOK_GLASS
