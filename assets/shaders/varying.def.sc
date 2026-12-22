vec3 a_position    : POSITION;
vec3 a_normal      : NORMAL;
vec2 a_texcoord0   : TEXCOORD0;
vec4 a_color0      : COLOR0;
vec4 a_tangent     : TANGENT;
vec4 i_data0       : TEXCOORD7;

vec3 v_position    : TEXCOORD1;
vec3 v_normal      : NORMAL;
vec2 v_texcoord0   : TEXCOORD0;
vec4 v_color0      : COLOR0;
vec4 v_tangent     : TANGENT;
vec3 v_worldDir    : TEXCOORD4;
vec2 v_screenPos   : TEXCOORD5;
flat float v_object : TEXCOORD6;
vec4 v_curClip     : TEXCOORD7;
vec4 v_prevClip    : TEXCOORD8;
