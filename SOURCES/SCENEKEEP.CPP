#include "SCENEKEEP.H"
#include "SETTINGS.H"

/* See SCENEKEEP.H. This is the setting; the scenes themselves are kept by
   ChangeCube (OBJECT.CPP), beside the code that clears a scene and loads the
   next, as a retail fix's code lives where it fixes and RETAILFIX.CPP holds its
   switch. */

S32 SceneKeep = 0;

static const T_SETTING SceneKeepSettings[] = {
    {"SceneKeep", NULL, "scene_keep", &SceneKeep, SETTING_OR_DEFAULT, 0, 0, SCENE_KEEP_MAX, NULL, NULL, NULL, NULL,
     "Scenes kept as they were left, resumed on the way back in through a change-of-scene zone: 0 off, every "
     "scene starts afresh (the original); 1 the scene just left; up to 4",
     SETTING_RECORDED, SETTING_BEFORE(0), SETTING_ABSENT_BEFORE},
};
#define SCENE_KEEP_SETTING_COUNT ((S32)(sizeof(SceneKeepSettings) / sizeof(SceneKeepSettings[0])))

void SceneKeep_ReadConfig(void) {
    Settings_ReadConfig(SceneKeepSettings, SCENE_KEEP_SETTING_COUNT);
}

void SceneKeep_WriteConfig(void) {
    Settings_WriteConfig(SceneKeepSettings, SCENE_KEEP_SETTING_COUNT);
}

void SceneKeep_RegisterCvars(void) {
    Settings_RegisterCvars(SceneKeepSettings, SCENE_KEEP_SETTING_COUNT);
}

const T_SETTING *SceneKeep_Settings(S32 *count) {
    *count = SCENE_KEEP_SETTING_COUNT;
    return SceneKeepSettings;
}
