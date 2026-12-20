#ifndef ZW_LIMITS_H
#define ZW_LIMITS_H

/* Combined effect packs use the native loader's expandable battle buffers. */
#define ZW_EFFECT_PACK_MAX_BYTES (4u * 1024u * 1024u)
/* Metadata slots, not preloaded 3D models. A lobby shares its two combatants'
   libraries with spectators; spectators' unused libraries are not imported. */
#define PORT_ZW_ROSTER_LIMIT 1024
#define PORT_ZW_EDITOR_LIMIT 256
#define PORT_ZW_TEXTURE_LIMIT 1024
#define PORT_ZW_RECIPE_BYTES (32u*1024u*1024u)
#define PORT_ZW_FUSION_MAX_COST 7
#define ZW_SCENE_MOTION_FIRST 56
#define ZW_SCENE_MOTION_TRACKS 8
#define ZW_SCENE_MOTION_MOVES 3
#define ZW_SCENE_MODEL_PARTS (ZW_SCENE_MOTION_FIRST + ZW_SCENE_MOTION_TRACKS * ZW_SCENE_MOTION_MOVES)
#endif
