#ifndef LUX_SCRIPT_TYPES_H
#define LUX_SCRIPT_TYPES_H

//----------------------------------------------

#include "LuxBase.h"

//----------------------------------------------

class iLuxEntity;
class cLuxMap;

//----------------------------------------------

/**
 * What a script 'cEntity' holds: the ID of an entity in a map. Scripts never get a pointer,
 * so a reference to a destroyed entity, or one kept from another map, is just invalid.
 */
class cLuxScriptEntityRef
{
public:
    cLuxScriptEntityRef() : mlID(-1), mlMapInstance(-1) {}

    static cLuxScriptEntityRef FromEntity(iLuxEntity *apEntity);

    /**
     * The entity in the current map, or NULL.
     */
    iLuxEntity *GetEntity() const;

    int mlID;
    int mlMapInstance;
};

//----------------------------------------------

/**
 * Registers the game's object types for scripts (cEntity and friends).
 * Must run before any script is built.
 */
void LuxRegisterScriptTypes(iLowLevelSystem *apLowLevelSystem);

//----------------------------------------------

#endif // LUX_SCRIPT_TYPES_H
