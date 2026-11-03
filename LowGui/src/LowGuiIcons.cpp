#include "LowGuiIcons.h"

namespace Low {
  namespace Gui {
    const char *get_icon_by_name(Util::Name p_IconName)
    {
      static const Util::Name l_Cube = N(cube);
      static const Util::Name l_File = N(file);
      static const Util::Name l_Sword = N(sword);
      static const Util::Name l_Trash = N(trash);
      static const Util::Name l_Plus = N(plus);
      static const Util::Name l_Key = N(key);
      static const Util::Name l_Fight = N(fight);
      static const Util::Name l_Search = N(search);
      static const Util::Name l_Clear = N(clear);
      static const Util::Name l_Position = N(position);
      static const Util::Name l_Physics = N(physics);
      static const Util::Name l_Sun = N(sun);
      static const Util::Name l_Bulb = N(bulb);
      static const Util::Name l_Cylinder = N(cylinder);
      static const Util::Name l_Sphere = N(sphere);
      static const Util::Name l_Floppy = N(floppy);
      static const Util::Name l_Robot = N(robot);
      static const Util::Name l_Skeleton = N(skeleton);
      static const Util::Name l_Person = N(person);
      static const Util::Name l_Route = N(route);
      static const Util::Name l_Crosshair = N(crosshair);
      static const Util::Name l_Waypoints = N(waypoints);
      static const Util::Name l_MousePointer = N(mouse_pointer);

      if (p_IconName == l_Cube) {
        return LOW_GUI_ICON_CUBE;
      } else if (p_IconName == l_File) {
        return LOW_GUI_ICON_FILE;
      } else if (p_IconName == l_Sword) {
        return LOW_GUI_ICON_SWORD;
      } else if (p_IconName == l_Trash) {
        return LOW_GUI_ICON_TRASH;
      } else if (p_IconName == l_Plus) {
        return LOW_GUI_ICON_PLUS;
      } else if (p_IconName == l_Key) {
        return LOW_GUI_ICON_KEY;
      } else if (p_IconName == l_Fight) {
        return LOW_GUI_ICON_FIGHT;
      } else if (p_IconName == l_Search) {
        return LOW_GUI_ICON_SEARCH;
      } else if (p_IconName == l_Clear) {
        return LOW_GUI_ICON_CLEAR;
      } else if (p_IconName == l_Position) {
        return LOW_GUI_ICON_POSITION;
      } else if (p_IconName == l_Physics) {
        return LOW_GUI_ICON_PHYSICS;
      } else if (p_IconName == l_Sun) {
        return LOW_GUI_ICON_SUN;
      } else if (p_IconName == l_Bulb) {
        return LOW_GUI_ICON_BULB;
      } else if (p_IconName == l_Cylinder) {
        return LOW_GUI_ICON_CYLINDER;
      } else if (p_IconName == l_Sphere) {
        return LOW_GUI_ICON_SPHERE;
      } else if (p_IconName == l_Floppy) {
        return LOW_GUI_ICON_FLOPPY;
      } else if (p_IconName == l_Robot) {
        return LOW_GUI_ICON_ROBOT;
      } else if (p_IconName == l_Skeleton) {
        return LOW_GUI_ICON_SKELETON;
      } else if (p_IconName == l_Person) {
        return LOW_GUI_ICON_PERSON;
      } else if (p_IconName == l_Route) {
        return LOW_GUI_ICON_ROUTE;
      } else if (p_IconName == l_Crosshair) {
        return LOW_GUI_ICON_CROSSHAIR;
      } else if (p_IconName == l_Waypoints) {
        return LOW_GUI_ICON_WAYPOINTS;
      } else if (p_IconName == l_MousePointer) {
        return LOW_GUI_ICON_MOUSE_POINTER;
      }

      return LOW_GUI_ICON_MISSING;
    }
  } // namespace Gui
} // namespace Low
