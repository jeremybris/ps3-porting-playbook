// Part of surfaces.cpp, for a game whose scene is a target of 1280x720 with two samples a pixel (scene_two_samples): light above white for HDR (hdr.h), and the player's colours (colour.h).
// Such a game draws its scene in 8 bits: what is brighter than white is cut off there, though its programs work it out. While HDR or a colour is wanted, the scene is drawn into a picture with floats that lies beside the game's own (`side`). The game's own gets
// the same with the light cut off before anybody looks at it, so everything the game does with it stays as it was. The two draws that take the light on are made a second time by rsx.cpp, from light to light, by the game's own programs:
//   1. two samples become one (side -> single), in the place where the finished picture is made      2. the glow, laid over it by blending (onto single, or onto `large` behind an upscaler)
// The first draw behind 1 is the glow or there is none (loading, some menus). Then come the signs, and before the first of them light_finish() ends it.
// A game that marks its finished scene (scene_marked, gpu.h) needs neither: scene_finished() takes the light on, smooth_edges() smooths both alike.
// Then light_look.frag puts in the player's colours; for HDR the result is the light picture of hdr_window.h, for SDR it goes into the game's picture. With neither wanted nothing of this happens.
static bool light_wanted() { return scene_curve[0] || scene_graded || scene_cut || scene_follow[0] ? hdr::active.load() : (scene_two_samples || scene_marked || scene_tone || scene_place != ~0u) && (hdr::active || colour::numbers().any || colour::black() != 0 || photo::hooks.load(std::memory_order_relaxed)); }      // the photo mode: always, or its first look would come a picture late
static bool light_image_of(VkFormat format, Surface& l, const Surface& like, u32 w, u32 h) {
    (Place&)l = like; l.scale = like.scale; l.form = like.form; l.aa_x = like.aa_x; l.aa_y = like.aa_y; if (l.image && l.width == w && l.height == h) return true; if (l.image) retire(l, l.kept); (Image&)l = {}; l.kept = {}; VkImageCreateInfo c{ VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO }; c.imageType = VK_IMAGE_TYPE_2D; c.format = format; c.extent = { w, h, 1 }; c.mipLevels = c.arrayLayers = 1; c.samples = VK_SAMPLE_COUNT_1_BIT;
    c.usage = VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT; if (!make_image(l, l.kept, c)) { (Image&)l = {}; if (lit_scene.told++ < 3) log("graphics: no memory for the scene's light"); return false; } l.view = make_view(l, VK_IMAGE_ASPECT_COLOR_BIT, {}, VK_IMAGE_VIEW_TYPE_2D, l.format); return true;
}
static bool light_image(Surface& l, const Surface& like, u32 w, u32 h) { return light_image_of(VK_FORMAT_R16G16B16A16_SFLOAT, l, like, w, h); }
static void follow_drop(); static void follow_gone(const Surface* s);
static void light_drop() { follow_drop(); lit_scene.of = lit_scene.from = lit_scene.now = nullptr; lit_scene.pending = lit_scene.done = false; for (Surface* l : { &lit_scene.side, &lit_scene.single, &lit_scene.large, &lit_scene.look, &lit_scene.soft, &lit_scene.door }) { if (l->image) retire(*l, l->kept); (Image&)*l = {}; l->kept = {}; } }
static VkDescriptorSetLayout curve_set; static VkPipelineLayout curve_layout; static VkPipeline curve_line;
static void light_stop() { if (curve_line) vkDestroyPipeline(device.device, curve_line, nullptr); if (curve_layout) vkDestroyPipelineLayout(device.device, curve_layout, nullptr); if (curve_set) vkDestroyDescriptorSetLayout(device.device, curve_set, nullptr); curve_line = VK_NULL_HANDLE; curve_layout = VK_NULL_HANDLE; curve_set = VK_NULL_HANDLE; if (lit_scene.white) vkDestroyPipeline(device.device, lit_scene.white, nullptr); if (lit_scene.white_layout) vkDestroyPipelineLayout(device.device, lit_scene.white_layout, nullptr); lit_scene.white = VK_NULL_HANDLE; lit_scene.white_layout = VK_NULL_HANDLE; light_drop(); for (VkPipeline& p : lit_scene.to) { if (p) vkDestroyPipeline(device.device, p, nullptr); p = VK_NULL_HANDLE; } if (lit_scene.layout) vkDestroyPipelineLayout(device.device, lit_scene.layout, nullptr); lit_scene.layout = VK_NULL_HANDLE; if (lit_scene.lens) vkDestroyPipeline(device.device, lit_scene.lens, nullptr); if (lit_scene.lens_layout) vkDestroyPipelineLayout(device.device, lit_scene.lens_layout, nullptr); lit_scene.lens = VK_NULL_HANDLE; lit_scene.lens_layout = VK_NULL_HANDLE; }
static void light_copy(Surface& a, Surface& b) { const Stretch e{ {}, { 1, 1 }, {}, { (float)a.width, (float)a.height }, { (float)a.width, (float)a.height } }; stretch(a, e, false, b, { {}, { b.width, b.height } }, false); }
static void light_flush() { if (!lit_scene.pending) return; lit_scene.pending = false; if (lit_scene.of) light_copy(lit_scene.side, *lit_scene.of); }      // the game's own picture gets what was drawn, without what is brighter than white
static Surface* light_seen() { Surface& s = lit_scene.side; if (!s.image || !light_image(lit_scene.single, s, s.width, s.height)) return nullptr; light_copy(s, lit_scene.single); for_shaders(lit_scene.single); return &lit_scene.single; }      // a copy of the scene so far, for a draw into it that looks at it
static bool light_begin(Surface& a, bool anew) {                       // the game draws its scene into a: true, and it goes into lit_scene.side
    if (lit_scene.of != &a) light_flush(); const bool again = lit_scene.of == &a && lit_scene.begun == frame && lit_scene.side.width == a.width && lit_scene.side.height == a.height; if (!light_image(lit_scene.side, a, a.width, a.height)) return false; lit_scene.side.bound = bind_count; lit_scene.of = &a; lit_scene.pending = true; if (again) return true; lit_scene.begun = frame; lit_scene.from = lit_scene.now = nullptr; lit_scene.done = false; if (!anew) light_copy(a, lit_scene.side); return true;
}
static void light_gone(const Surface* s) { follow_gone(s); if (lit_scene.of == s) { lit_scene.of = nullptr; lit_scene.pending = false; } if (lit_scene.from == s) lit_scene.from = nullptr; }
// Memory goes into a picture with floats through one with eight bits
static Surface* floats_door(Surface& s) { return light_image_of(s.form.format, lit_scene.door, s, s.width, s.height) ? &lit_scene.door : nullptr; }
static void floats_through(Surface& door, Surface& s, const Rect& host) { const Stretch e{ {}, { 1, 1 }, {}, { (float)door.width, (float)door.height }, { (float)door.width, (float)door.height } }; stretch(door, e, false, s, { { (s32)host.x0, (s32)host.y0 }, { host.x1 - host.x0, host.y1 - host.y0 } }, false); }
static void floats_turn(bool on) {                                     // the places of scene_place change to floats or back, and keep what is drawn there: a game that is paused shows its last scene and draws no new one
    scene_floats = on; floats_seen = {}; if (on) pipes_in_floats(); std::vector<Surface*> old; for (Surface* s : surfaces) if (of_floats(*s) && s->form.format == VK_FORMAT_B8G8R8A8_UNORM && in_floats(*s) != on) old.push_back(s);
    for (Surface* s : old) if (std::find(surfaces.begin(), surfaces.end(), s) != surfaces.end()) { if (!s->valid.empty()) if (Surface* n = make(*s, s->form, s->temporary, s->scale)) { light_copy(*s, *n); if (!s->dirty.empty()) remember(*n); n->valid = s->valid; n->dirty = s->dirty; n->painted = ++paint_clock; n->hollow = s->hollow; n->numbers = s->numbers; n->used = s->used; n->aa_x = s->aa_x; n->aa_y = s->aa_y; } remove(s); }
}
static void light_picture() {                                          // a picture is over
    light_flush(); lit_scene.from = lit_scene.now = nullptr; lit_scene.done = lit_scene.over = lit_scene.looked = false; const bool on = light_wanted(); if (on != lit_scene.on) { lit_scene.on = on; now_stamp = 0; if (scene_place != ~0u) floats_turn(on); if (!on) light_drop(); else log("graphics: the scene keeps its light above white (%s)", hdr::active ? "HDR" : "colours"); }
}
bool light_is_side(const Image* i) { return i && (i == &lit_scene.side || (!wides.empty() && wide_twin(i)) || (scene_floats && in_floats(*static_cast<const Surface*>(i)))); }    // rsx.cpp: what is drawn there must keep its alpha in range (shaders.cpp, into_light)
bool light_due(const Image* target) { return lit_scene.on && target && lit_scene.from == target && lit_scene.now && !lit_scene.done; }      // the finished scene lies in target, and its light has not been put in yet
bool light_glow(VkImageView looked_at) { for (Surface* x : surfaces) if (x != lit_scene.of && x != lit_scene.from) for (const Look& l : x->kept.looks) if (l.view == looked_at) return true; return false; }      // it looks at something that was drawn: no sign does that as the first
// After a draw into b that looked at the picture behind looked_at: has it taken the scene on? 1 or 2 (above), and the same draw is wanted into `target`, for 1 from `source` in place of what it looked at
int light_step(const Bound& b, VkImageView looked_at, Image*& target, VkDescriptorImageInfo& source) {
    // Switched on while the game shows a scene that it drew before (paused, loading): the light picture begins with what is there. What was brighter than white comes back with the next scene
    if (lit_scene.on && !lit_scene.of && b.width == 1280 && b.height == 720) for (Surface* x : surfaces) if (x->aa_x == 2 && !x->temporary && eight_bits(*x)) { bool looks = false; for (const Look& l : x->kept.looks) looks |= l.view == looked_at; if (looks) { if (light_begin(*x, false)) lit_scene.pending = false; break; } }
    if (!lit_scene.on || !lit_scene.of || lit_scene.done || !b.colour[0] || b.colour[1] || b.width != 1280 || b.height != 720 || light_is_side(b.colour[0])) return 0; Surface& d = *static_cast<Surface*>(b.colour[0]); if (light_due(&d)) { if (!light_glow(looked_at)) return 0; target = lit_scene.now; return 2; }
    if (lit_scene.from || &d == lit_scene.of || d.temporary || d.aa_x != 1) return 0; for (const Look& l : lit_scene.of->kept.looks) if (l.view == looked_at) { if (!light_image(lit_scene.single, d, d.width, d.height)) return 0; for_shaders(lit_scene.side); render_end(); source.imageView = look_at(lit_scene.side, lit_scene.side.kept, l.swizzle, VK_IMAGE_VIEW_TYPE_2D, lit_scene.side.format); source.imageLayout = lit_scene.side.layout; target = &lit_scene.single; lit_scene.from = &d; lit_scene.now = nullptr; return 1; } return 0;
}
struct LightLook { float look[4][4]; float white, black, above; u32 hdr; };
static void light_looked(Surface& to, bool hdr_) {                     // lit_scene.now with the player's colours into `to`
    if (!lit_scene.layout) lit_scene.layout = pipeline_layout(stretch_set, VK_SHADER_STAGE_FRAGMENT_BIT, sizeof(LightLook)); VkPipeline& l = lit_scene.to[hdr_]; if (!l) l = make_drawing(to.format, k_light_look_frag, sizeof k_light_look_frag, false, hdr_ ? 15 : 7, lit_scene.layout);
    const colour::Numbers n = colour::numbers(); LightLook p{}; memcpy(p.look, n.v, 64); p.white = colour::white_of(n); p.black = colour::black(); p.above = hdr::wish.look == hdr::FAITHFUL ? 0.6f : hdr::wish.look == hdr::STRONG ? 1.8f : 1; p.hdr = hdr_; for_shaders(*lit_scene.now); const VkDescriptorImageInfo i{ stretch_samplers[0], lit_scene.now->view, lit_scene.now->layout };
    draw_into(to, { {}, { to.width, to.height } }, false, l, &i, 1, lit_scene.layout); VkCommandBuffer c = cb(); vkCmdPushConstants(c, lit_scene.layout, VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof p, &p); vkCmdDraw(c, 3, 1, 0, 0); vkCmdEndRendering(c);
}
void light_stepped(int step, const Bound&, bool made) {                // the second draw is made
    if (!made) { lit_scene.from = lit_scene.now = nullptr; if (lit_scene.told++ < 3) log("graphics: the scene's light could not be taken on (step %d)", step); return; } if (step == 1) lit_scene.now = &lit_scene.single; else light_finish();
}
// The photo mode's lens (photo_hooks.h): the scene with its light goes through photo_soft.frag before the colours are put in. The numbers of the depth are those of the scene's camera (scene_drawn)
struct LightSoft { float size[2], to_z, add_z, focus, circle, most, of, look; };
static void light_soft(Surface& d) {
    auto* h = photo::hooks.load(); Surface* z = static_cast<Surface*>(scene_depth); if (!h || !z || !deep(*z) || !(scene_far > scene_near) || !(scene_near > 0)) return; const float to_z = -(scene_far - scene_near) / scene_near, add_z = scene_far / scene_near; const photo::Lens l = h->lens(0, to_z, add_z, scene_far, 1); if (!l.own || l.circle < 0.05f) return;
    if (!light_image(lit_scene.soft, d, d.width, d.height)) return; if (!lit_scene.lens_layout) lit_scene.lens_layout = pipeline_layout(stretch_set, VK_SHADER_STAGE_FRAGMENT_BIT, sizeof(LightSoft)); if (!lit_scene.lens) lit_scene.lens = make_drawing(lit_scene.soft.format, k_photo_soft_frag, sizeof k_photo_soft_frag, false, 15, lit_scene.lens_layout);
    const float k = (float)d.height / 704; LightSoft p{ { (float)d.width, (float)d.height }, to_z, add_z, l.focus, l.circle * k, l.most * k, l.of, l.look }; for_shaders(*lit_scene.now); for_shaders(*z); const VkDescriptorImageInfo i[2] = { { stretch_samplers[1], lit_scene.now->view, lit_scene.now->layout }, { stretch_samplers[0], look_at(*z, z->kept, {}, VK_IMAGE_VIEW_TYPE_2D, z->format), z->layout } };
    draw_into(lit_scene.soft, { {}, { d.width, d.height } }, false, lit_scene.lens, i, 2, lit_scene.lens_layout); VkCommandBuffer c = cb(); vkCmdPushConstants(c, lit_scene.lens_layout, VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof p, &p); vkCmdDraw(c, 3, 1, 0, 0); vkCmdEndRendering(c); lit_scene.now = &lit_scene.soft;
}
// scene_place (gpu.h): the draw that has just looked at the scene in floats went to the screen: that was the last of the scene. rsx.cpp has left its pass
bool scene_over_due(const Bound& b) { return floats_seen.s && scene_floats && !lit_scene.done && b.colour[0] && !b.colour[1] && b.width == 1280 && b.height == 720 && !light_is_side(b.colour[0]); }
void scene_over_white(const Bound& b) {
    Surface &d = *static_cast<Surface*>(b.colour[0]), &x = *floats_seen.s; const float part[2] = { (float)floats_seen.w / (float)std::max(1u, x.w), (float)floats_seen.h / (float)std::max(1u, x.h) }; floats_seen = {}; if (d.temporary || d.aa_x != 1 || !light_image(lit_scene.single, d, d.width, d.height)) return;
    if (!lit_scene.white_layout) lit_scene.white_layout = pipeline_layout(stretch_set, VK_SHADER_STAGE_FRAGMENT_BIT, sizeof part); if (!lit_scene.white) lit_scene.white = make_drawing(lit_scene.single.format, k_light_over_frag, sizeof k_light_over_frag, false, 15, lit_scene.white_layout);
    for_shaders(d); for_shaders(x); const VkDescriptorImageInfo i[2] = { { stretch_samplers[0], look_at(d, d.kept, {}, VK_IMAGE_VIEW_TYPE_2D, d.format), d.layout }, { stretch_samplers[1], look_at(x, x.kept, {}, VK_IMAGE_VIEW_TYPE_2D, x.format), x.layout } };
    draw_into(lit_scene.single, { {}, { d.width, d.height } }, false, lit_scene.white, i, 2, lit_scene.white_layout); VkCommandBuffer c = cb(); vkCmdPushConstants(c, lit_scene.white_layout, VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof part, part); vkCmdDraw(c, 3, 1, 0, 0); vkCmdEndRendering(c);
    lit_scene.from = &d; lit_scene.now = &lit_scene.single; light_finish();
}
bool scene_light(VkImage& image, u32& w, u32& h) { const Surface& l = lit_scene.look; if (!hdr::active || !lit_scene.done || !l.image) return false; image = l.image; w = l.width; h = l.height; return true; }      // of the picture that is about to be shown, its layout is GENERAL
void light_end() { if (light_due(lit_scene.from)) light_finish(); }    // before a picture without signs is looked at
void light_finish() {                                                  // nothing of the scene comes any more
    lit_scene.done = true; Surface& d = *lit_scene.from; static bool told; if (!std::exchange(told, true)) log("graphics: the first scene with its light, %ux%u", d.width, d.height);
    light_soft(d); if (Surface& l = lit_scene.soft; l.image && !photo::hooks) { retire(l, l.kept); (Image&)l = {}; l.kept = {}; }      // the photo mode is over: its picture of the size of the scene goes
    if (hdr::active) { if (!light_image(lit_scene.look, d, d.width, d.height)) return; light_looked(lit_scene.look, true); to_layout(lit_scene.look, VK_IMAGE_LAYOUT_GENERAL, VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT, VK_ACCESS_2_MEMORY_READ_BIT); render_end(); const u32 all[1][8] = { { 0, 0, d.width, d.height, 0, 0, d.width, d.height } }; hdr_scene_here({ &d, { {}, { d.width, d.height } }, 0, 0, 1280, 720 }, lit_scene.look.view, lit_scene.look.image, d.width, d.height, all, 1); }
    else light_looked(d, false);
    state_count++;
}
// ---- The second kind of game (scene_curve): one picture of 8 bits with depth, whose programs work in linear light and store it with the curve of sRGB, cut off at white. For HDR the scene goes into `side` here too, and the game's own picture gets it cut
// off as soon as somebody looks at it. Glow, colour tables and smoothing stay the game's own, in 8 bits. When the finished picture lies on the screen, before the signs, light_curve.frag puts what was cut off on top of it.
// The scene begins where colour and depth are cleared together (a stencil that is left alone makes no difference), and is over when its picture is drawn on without a depth test after something has looked at it: many games turn the same two places over for their effects
static bool light_curve_scene(const State& st, Surface& a, u32 anew) {
    if (lit_scene.done) return false; if (anew & 1) { if (!light_begin(a, true)) return false; lit_scene.looked = lit_scene.over = false; return true; }
    if (lit_scene.of != &a || lit_scene.begun != frame || lit_scene.over) return false; if (lit_scene.looked && !st(0xA74)) { lit_scene.over = true; return false; } return light_begin(a, false);
}
static void light_looked() { light_flush(); lit_scene.looked = true; }
bool light_put_due(const Bound& b, const VkImageView* looked_at, u32 count) {      // after a draw: was it the one that brings the finished scene to the screen?
    if (!lit_scene.on || !lit_scene.of || lit_scene.begun != frame || !lit_scene.looked || lit_scene.done || b.colours != 1 || b.depth || b.width != 1280 || b.height != 720 || !b.colour[0] || !eight_bits(*static_cast<Surface*>(b.colour[0]))) return false;
    for (Surface* x : surfaces) if (x != b.colour[0] && x->w >= scene_curve[0] && x->h >= scene_curve[1] && x->w <= scene_curve[0] + 32 && x->h <= scene_curve[1] + 32) for (const Look& l : x->kept.looks) for (u32 i = 0; i < count; i++) if (l.view == looked_at[i]) return true; return false;
}
void light_put_out(const Bound& b) {
    Surface& d = *static_cast<Surface*>(b.colour[0]); lit_scene.done = true; light_flush(); if (!light_image(lit_scene.look, d, d.width, d.height)) return;
    if (!curve_line) { auto binding = [](u32 i) { return VkDescriptorSetLayoutBinding{ i, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1, VK_SHADER_STAGE_FRAGMENT_BIT, nullptr }; }; curve_set = set_layout({ binding(0), binding(1) }); curve_layout = pipeline_layout(curve_set, VK_SHADER_STAGE_FRAGMENT_BIT, 4); curve_line = make_drawing(VK_FORMAT_R16G16B16A16_SFLOAT, k_light_curve_frag, sizeof k_light_curve_frag, false, 15, curve_layout); }
    const float above = hdr::wish.look == hdr::FAITHFUL ? 1 : hdr::wish.look == hdr::STRONG ? 3.5f : 2; for_shaders(d); for_shaders(lit_scene.side); const VkDescriptorImageInfo i[2] = { { stretch_samplers[0], look_at(d, d.kept, {}, VK_IMAGE_VIEW_TYPE_2D, d.format), d.layout }, { stretch_samplers[1], lit_scene.side.view, lit_scene.side.layout } };
    draw_into(lit_scene.look, { {}, { d.width, d.height } }, false, curve_line, i, 2, curve_layout); VkCommandBuffer c = cb(); vkCmdPushConstants(c, curve_layout, VK_SHADER_STAGE_FRAGMENT_BIT, 0, 4, &above); vkCmdDraw(c, 3, 1, 0, 0); vkCmdEndRendering(c);
    static bool told; if (!std::exchange(told, true)) log("graphics: the first scene with its light, %ux%u, onto %ux%u", lit_scene.side.width, lit_scene.side.height, d.width, d.height); to_layout(lit_scene.look, VK_IMAGE_LAYOUT_GENERAL, VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT, VK_ACCESS_2_MEMORY_READ_BIT); render_end();
    const u32 all[1][8] = { { 0, 0, d.width, d.height, 0, 0, d.width, d.height } }; hdr_scene_here({ &d, { {}, { d.width, d.height } }, 0, 0, 1280, 720 }, lit_scene.look.view, lit_scene.look.image, d.width, d.height, all, 1); state_count++;
}
// ---- The third kind (scene_graded): a scene with floats, brought into 8 bits by the last draw in front of the signs. rsx.cpp makes that draw a second time, into `look`. Two views in one picture: each has such a draw, the second goes beside the first
bool light_grade_due(const Bound& b, const VkImageView* looked_at, u32 count, Image*& target) {
    if (!lit_scene.on || b.colours != 1 || b.width != 1280 || b.height != 720 || !b.colour[0] || !eight_bits(*static_cast<Surface*>(b.colour[0]))) return false; Surface& d = *static_cast<Surface*>(b.colour[0]); bool scene = false;
    for (Surface* x : surfaces) if (x != &d && x->format == VK_FORMAT_R16G16B16A16_SFLOAT && x->w >= b.width && x->h >= b.height) for (const Look& l : x->kept.looks) for (u32 i = 0; i < count; i++) scene |= l.view == looked_at[i]; if (!scene) return false;
    const bool more = lit_scene.from == &d && lit_scene.begun == frame && lit_scene.look.width == d.width && lit_scene.look.height == d.height; if (!light_image(lit_scene.look, d, d.width, d.height)) return false; if (!more) light_copy(d, lit_scene.look); lit_scene.from = &d; lit_scene.begun = frame; target = &lit_scene.look; return true;
}
void light_graded(const Bound& b, const s32 (&part)[4], bool made) {   // only the part of this draw is handed over: what the game has drawn on the first view since then stays a sign
    Surface& d = *static_cast<Surface*>(b.colour[0]); if (!made) { lit_scene.from = nullptr; if (lit_scene.told++ < 3) log("graphics: the scene's light could not be drawn"); return; } const s32 x = std::clamp(part[0], 0, (s32)d.width), y = std::clamp(part[1], 0, (s32)d.height); const u32 w = (u32)std::clamp(part[2], 0, (s32)d.width - x), h = (u32)std::clamp(part[3], 0, (s32)d.height - y); if (!w || !h) return;
    lit_scene.done = true; static bool told; if (!std::exchange(told, true)) log("graphics: the first scene with its light, %ux%u", d.width, d.height);
    to_layout(lit_scene.look, VK_IMAGE_LAYOUT_GENERAL, VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT, VK_ACCESS_2_MEMORY_READ_BIT); render_end(); const u32 all[1][8] = { { (u32)x, (u32)y, (u32)x + w, (u32)y + h, 0, 0, w, h } }; hdr_scene_here({ &d, { { x, y }, { w, h } }, 0, 0, 1280, 720 }, lit_scene.look.view, lit_scene.look.image, d.width, d.height, all, 1); state_count++;
}
// ---- The fourth kind (scene_tone): the scene is a picture with floats anyway, and one last draw does exposure, contrast and colours and writes 8 bits, cut off at white by the clamps in its program. rsx.cpp makes that draw a second time into `single`, with
// those clamps open: up to white both are the same. The signs come behind it, so the light is complete at once. A picture whose last draw is not known like this (a film, a menu) stays as in SDR, at the brightness of white
bool light_tone_due(const Bound& b, VkImageView looked_at) {           // after a draw without blending that looked at this: was it the last one of the scene?
    if (!lit_scene.on || lit_scene.done || b.colours != 1 || b.width != 1280 || b.height != 720 || !b.colour[0] || !eight_bits(*static_cast<Surface*>(b.colour[0]))) return false;
    for (Surface* x : surfaces) if (x != b.colour[0] && x->format == VK_FORMAT_R16G16B16A16_SFLOAT && x->w == 1280 && x->rows == 720) for (const Look& l : x->kept.looks) if (l.view == looked_at) return true; return false;
}
Image* light_tone_target(const Bound& b) { Surface& d = *static_cast<Surface*>(b.colour[0]); return light_image(lit_scene.single, d, d.width, d.height) ? &lit_scene.single : nullptr; }
void light_tone_done(const Bound& b, bool made) { lit_scene.done = true; if (!made) { if (lit_scene.told++ < 3) log("graphics: the scene's light could not be taken on"); return; } lit_scene.from = static_cast<Surface*>(b.colour[0]); lit_scene.now = &lit_scene.single; light_finish(); }
// ---- The fifth kind, which hands its scene on (scene_follow): 8 bits, two samples a pixel, stored with the curve of sRGB. The scene goes into `side` here as well. From there the game's own draws carry it on: glow laid over it, exposure, a copy, and that copy is drawn by the
// interface onto the screen, one picture later and out of two that take turns. So every picture that such a draw makes has a twin with floats, in the display's code, 1 = white. A twin counts until something else is written into its picture (follow_old), and
// begins as a copy of it, so that what the draw blends with is there. On the screen the scene is complete: what comes behind are signs. A second look at the scene on the same screen (a map with a picture in it) is a sign, too
struct Twin { Surface* of; Surface light{}; bool right = false; u64 used = 0; }; static std::vector<std::unique_ptr<Twin>> twins; static Surface* follows_into; static Twin* follows_twin;
static bool follow_any() { return !twins.empty(); } static void light_drawn(const Image* i) { if (i == &lit_scene.side && lit_scene.of) lit_scene.pending = true; }      // drawn there: the game's own picture is behind again
static void follow_drop() { for (auto& t : twins) if (t->light.image) retire(t->light, t->light.kept); twins.clear(); follows_into = nullptr; follows_twin = nullptr; }
static void follow_gone(const Surface* s) { for (size_t i = 0; i < twins.size(); i++) if (twins[i]->of == s) { if (follows_twin == twins[i].get()) follows_twin = nullptr, follows_into = nullptr; if (twins[i]->light.image) retire(twins[i]->light, twins[i]->light.kept); twins.erase(twins.begin() + (long long)i); return; } }
static void follow_old(const Surface* s) { for (auto& t : twins) if (t->of == s) t->right = false; }
static bool follow_scene(Surface& a, const Bound& b, bool anew) {      // the game draws into a: is it the scene, or something laid over it before it is handed on?
    if (!eight_bits(a) || !((a.aa_x == 2 && a.aa_y == 1 && b.width == scene_follow[0] && b.height == scene_follow[1]) || (lit_scene.of == &a && lit_scene.begun == frame))) return false; return light_begin(a, anew);
}
static Surface* follow_light(Surface* s) {                             // the light that goes with this picture now, or null
    if (lit_scene.of == s && lit_scene.begun == frame && lit_scene.side.image) return &lit_scene.side; for (auto& t : twins) if (t->of == s && t->right && t->light.image && t->light.width == s->width && t->light.height == s->height) return &t->light; return nullptr;
}
static Surface* follow_seen(VkImageView v, Swizzle* order = nullptr) { auto of = [&](Surface* s) { for (const Look& l : s->kept.looks) if (l.view == v) { if (order) *order = l.swizzle; return true; } return false; }; if (lit_scene.of && of(lit_scene.of)) return follow_light(lit_scene.of); for (auto& t : twins) if (of(t->of)) return follow_light(t->of); return nullptr; }
static bool on_screen(const Bound& b) { return b.width == 1280 && b.height == 720; }
bool follow_due(const Bound& b, const VkImageView* looked_at, u32 count) {      // before a draw without depth. Small pictures (glow, the measuring of brightness) stay the game's own
    if (!lit_scene.on || b.colours != 1 || !b.colour[0] || !eight_bits(*static_cast<Surface*>(b.colour[0])) || !(on_screen(b) || (b.width == scene_follow[0] && b.height == scene_follow[1]))) return false; Surface* d = static_cast<Surface*>(b.colour[0]); if (d->aa_x != 1 || d->swizzled) return false;
    if (on_screen(b)) { if (hdr_tracks(d)) return false; } else if (follow_light(d)) return true; for (u32 i = 0; i < count; i++) if (follow_seen(looked_at[i])) return true; return false;
}
bool follow_begin(const Bound& b) {
    Surface& d = *static_cast<Surface*>(b.colour[0]); if (on_screen(b)) { follows_twin = nullptr; follows_into = &lit_scene.look; if (!light_image(lit_scene.look, d, d.width, d.height)) return false; light_copy(d, lit_scene.look); return true; }
    follows_twin = nullptr; for (auto& t : twins) if (t->of == &d) follows_twin = t.get(); if (!follows_twin) { if (twins.size() >= 6) follow_gone((*std::min_element(twins.begin(), twins.end(), [](auto& x, auto& y) { return x->used < y->used; }))->of); twins.push_back(std::make_unique<Twin>()); follows_twin = twins.back().get(); follows_twin->of = &d; }
    follows_twin->used = frame; follows_into = &follows_twin->light; const bool there = follow_light(&d) != nullptr; if (!light_image(follows_twin->light, d, d.width, d.height)) return false; if (!there) light_copy(d, follows_twin->light); return true;
}
Image* follow_target() { return follows_into; }
bool follow_source(VkImageView looked_at, VkDescriptorImageInfo& out) { Swizzle order{}; Surface* l = follow_seen(looked_at, &order); if (!l || l == follows_into) return false; for_shaders(*l); render_end(); out.imageView = look_at(*l, l->kept, order, VK_IMAGE_VIEW_TYPE_2D, l->format); out.imageLayout = l->layout; return true; }
void follow_done(const Bound& b, bool made) {
    if (!made) { if (lit_scene.told++ < 3) log("graphics: the scene's light could not be taken on"); return; } if (follows_twin) { follows_twin->right = true; return; }
    Surface &d = *static_cast<Surface*>(b.colour[0]), &l = lit_scene.look; static bool told; if (!std::exchange(told, true)) log("graphics: the first scene with its light, %ux%u, onto %ux%u", lit_scene.side.width, lit_scene.side.height, d.width, d.height); to_layout(l, VK_IMAGE_LAYOUT_GENERAL, VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT, VK_ACCESS_2_MEMORY_READ_BIT); render_end();
    const u32 all[1][8] = { { 0, 0, d.width, d.height, 0, 0, d.width, d.height } }; hdr_scene_here({ &d, { {}, { d.width, d.height } }, 0, 0, 1280, 720 }, l.view, l.image, d.width, d.height, all, 1); state_count++;
}
