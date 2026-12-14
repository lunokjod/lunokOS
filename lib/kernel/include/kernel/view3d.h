// **The 3D view, a control of the system** (1.1.83, the owner: *«make the 3D control a UI control and the die a model loaded with
// its textures … the app can create a View3D UI … this control has to serve every kind of 3D view»*). A page that drew a cube from
// Lua paid the projection, the cutting of every texture and every pixel through the bridge, for each frame of a finger — and it
// paid it inside the interpreter, which is the one thing that has no room for it (docs/30, docs/75).
//
// Here the model is a file, the projection and the sample of the textures are C++, and the page says only three things: which
// model, from where it looks at it, and how the model is turned. **The pose is the page's and the pixels are the system's**, which
// is what lets a game roll a die and a viewer of models stand still with the same control (docs/30, docs/90).
//
// **The model is `V3D1`**, a text a person can write and a tool can generate (`tools/make_dice_faces.py`):
//
//     V3D1
//     v 1 -1 1          # a vertex, in the model's own units
//     t 0 1             # a texture coordinate, from 0 to 1
//     f face1.ics 1/1 2/2 3/3 4/4    # a face of three or four corners, its texture and its corners
//
// A texture is a path beside the model (`face1.ics`) or an absolute one; `-` is a face with no texture, which is paper and its
// edges. The sample of a texture is the ink of the nibble and nothing else, because the glass of this system has two inks and a
// four-bit texture that is mapped to greys would be a texture the `du` pass throws away (docs/30, docs/93).
#ifndef LUNOK_KERNEL_VIEW3D_H
#define LUNOK_KERNEL_VIEW3D_H

#include <stdint.h>

#include "luabind/luabind.h"

namespace kernel {
namespace view3d {

// **What a page says about its view**: the model, the turn, the camera, the fit and the two inks (see `luabind.h`).
using View = luabind::UIView3D;
using Info = luabind::UIView3DInfo;

// The ceilings of a model: the die is eight vertices and six faces, and a viewer of models is not a board whose memory is one
// megabyte. `kMostText` is also the size of the scratch that reads the text of the model, so a file that asks for more is
// refused with a reason instead of half loaded (docs/75). **The textures are not in it**: they are read straight into the
// block of the model (1.1.88), so a texture is as big as the memory that is not the heap allows.
const uint16_t kMostVertices = 512;
const uint16_t kMostTexcoords = 1024;
const uint16_t kMostFaces = 256;
const uint16_t kMostTextures = 16;
const uint32_t kMostText = 8192;

// **The model of this control is painted** with the view the page says, and the damage is left in the canvas: what the pixels of
// the scene cost is a walk of the model here and not a call of the bridge per block (docs/30). False is a model that could not be
// loaded, and `info` says why.
bool draw(int16_t slot, const View& view, const char* mode);

// **The model is loaded and not drawn**, which is what a page that wants to know whether its file is there asks (docs/30).
bool load(int16_t slot, const char* path, Info& info);

// **The model is let go**: a page that changes model, or that leaves the page, gives the block back (docs/75).
void forget(int16_t slot);

}  // namespace view3d
}  // namespace kernel

#endif  // LUNOK_KERNEL_VIEW3D_H
