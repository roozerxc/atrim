#include "engine/Updater.h"
#include "system/FrameProfiler.h"

#include "engine/Updateable.h"
#include "system/LowLevelSystem.h"
#include "system/Platform.h"

namespace hpl
{

//////////////////////////////////////////////////////////////////////////
// CONSTRUCTORS
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

cUpdater::cUpdater(iLowLevelSystem *apLowLevelSystem)
{
    mpCurrentUpdates = NULL;
    msCurrentUpdates = "";

    mpLowLevelSystem = apLowLevelSystem;
}

//-----------------------------------------------------------------------

cUpdater::~cUpdater()
{
}

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// PUBLIC METHOD
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

void cUpdater::BroadcastMessageToAll(eUpdateableMessage aMessage, double adX)
{
    for(tUpdateableListIt it = mlstGlobalUpdateableList.begin(); it != mlstGlobalUpdateableList.end(); ++it)
    {
        iUpdateable *pUpdateable = *it;
        pUpdateable->RunMessage(aMessage, adX);
    }

    tUpdateContainerMapIt contIt = m_mapUpdateContainer.begin();
    for(; contIt != m_mapUpdateContainer.end(); ++contIt)
    {
        tUpdateableList *pUpdateList = &contIt->second;

        for(tUpdateableListIt it = pUpdateList->begin(); it != pUpdateList->end(); ++it)
        {
            iUpdateable *pUpdateable = *it;
            HPL_PROFILE_SCOPE(pUpdateable->GetName().c_str());
            pUpdateable->RunMessage(aMessage, adX);
        }
    }
}

//-----------------------------------------------------------------------

void cUpdater::RunMessage(eUpdateableMessage aMessage, double adX)
{
    if(aMessage != eUpdateableMessage_Update)
    {
        for(tUpdateableListIt it = mlstGlobalUpdateableList.begin(); it != mlstGlobalUpdateableList.end(); ++it)
        {
            iUpdateable *pUpdateable = *it;
            HPL_PROFILE_SCOPE(pUpdateable->GetName().c_str());
            pUpdateable->RunMessage(aMessage, adX);
        }

        if(mpCurrentUpdates)
        {
            tUpdateableList *pCurrentUpdateContainer = mpCurrentUpdates;
            for(tUpdateableListIt it = mpCurrentUpdates->begin(); it != mpCurrentUpdates->end(); ++it)
            {
                iUpdateable *pUpdateable = *it;
                HPL_PROFILE_SCOPE(pUpdateable->GetName().c_str());
                pUpdateable->RunMessage(aMessage, adX);

                //In case the container is change, do not do any more updating.
                if(mpCurrentUpdates != pCurrentUpdateContainer)
                {
                    break;
                };
            }
        }
    }
    else
    {
        for(tUpdateableListIt it = mlstGlobalUpdateableList.begin(); it != mlstGlobalUpdateableList.end(); ++it)
        {
            iUpdateable *pUpdateable = *it;
            //Log("pUpdateable %d, ", pUpdateable);
            //Log("'%s'\n", pUpdateable->GetName().c_str());

            START_TIMING_EX(pUpdateable->GetName().c_str(), game)
            HPL_PROFILE_SCOPE(pUpdateable->GetName().c_str());
            pUpdateable->RunMessage(aMessage, adX);
            STOP_TIMING(game)
        }

        if(mpCurrentUpdates)
        {
            tUpdateableList *pCurrentUpdateContainer = mpCurrentUpdates;
            for(tUpdateableListIt it = mpCurrentUpdates->begin(); it != mpCurrentUpdates->end(); ++it)
            {
                iUpdateable *pUpdateable = *it;
                //Log("pUpdateable %d, ", pUpdateable);
                //Log("'%s'\n", pUpdateable->GetName().c_str());

                START_TIMING_EX(pUpdateable->GetName().c_str(), game)
                HPL_PROFILE_SCOPE(pUpdateable->GetName().c_str());
                pUpdateable->RunMessage(aMessage, adX);
                STOP_TIMING(game)

                //In case the container is change, do not do any more updating.
                if(mpCurrentUpdates != pCurrentUpdateContainer)
                {
                    break;
                };
            }
        }
    }
}

//-----------------------------------------------------------------------


bool cUpdater::SetContainer(tString asContainer)
{
    tUpdateContainerMapIt it = m_mapUpdateContainer.find(asContainer);
    if(it == m_mapUpdateContainer.end())
    {
        return false;
    }

    if(&it->second == mpCurrentUpdates)
    {
        return true;
    }

    tString sOldContainer = msCurrentUpdates;

    /////////////////////////////////
    //Determine if the log updater should be active or not
    msCurrentUpdates = asContainer;
    /*if(msCurrentUpdates == "Default")
    {
        SetUpdateLogActive(true);
    }
    else
    {
        SetUpdateLogActive(false);
    }*/
    //SetUpdateLogActive(true);

    /////////////////////////////////
    // If was a previous container, send leave message
    if(mpCurrentUpdates)
    {
        for(tUpdateableListIt it = mpCurrentUpdates->begin(); it != mpCurrentUpdates->end(); ++it)
        {
            iUpdateable *pUpdateable = *it;
            pUpdateable->OnLeaveContainer(asContainer);
        }
    }

    mpCurrentUpdates = &it->second;

    /////////////////////////////////
    // Send enter message
    for(tUpdateableListIt it = mpCurrentUpdates->begin(); it != mpCurrentUpdates->end(); ++it)
    {
        iUpdateable *pUpdateable = *it;
        pUpdateable->OnEnterContainer(sOldContainer);
    }

    return true;
}

//-----------------------------------------------------------------------

tString cUpdater::GetCurrentContainerName()
{
    if(mpCurrentUpdates == NULL)
    {
        return "";
    }

    return msCurrentUpdates;

}

//-----------------------------------------------------------------------

bool cUpdater::AddContainer(tString asName)
{
    //Create the value for the map with key and Updateable
    tUpdateContainerMap::value_type val = tUpdateContainerMap::value_type(
            asName, tUpdateableList());
    //Add it to the map
    m_mapUpdateContainer.insert(val);

    return true;
}

//-----------------------------------------------------------------------

bool cUpdater::AddUpdate(tString asContainer, iUpdateable* apUpdate)
{
    if(apUpdate == NULL)
    {
        Error("Couldn't add NULL updatable!\n");
        return false;
    }

    //Search the map for the container name
    tUpdateContainerMapIt it = m_mapUpdateContainer.find(asContainer);
    if(it == m_mapUpdateContainer.end())
    {
        return false;
    }

    //Add the updatable
    it->second.push_back(apUpdate);

    return true;
}

//-----------------------------------------------------------------------

bool cUpdater::AddGlobalUpdate(iUpdateable* apUpdate)
{
    mlstGlobalUpdateableList.push_back(apUpdate);
    return true;
}

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// PRIVATE METHODS
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------



//-----------------------------------------------------------------------
}
