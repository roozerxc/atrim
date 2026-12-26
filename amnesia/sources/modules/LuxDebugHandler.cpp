#include "LuxDebugHandler.h"

#include "LuxMap.h"
#include "LuxPlayer.h"
#include "LuxPlayerHands.h"
#include "LuxPlayerHelpers.h"
#include "LuxMapHandler.h"
#include "LuxInputHandler.h"
#include "LuxMoveState_Normal.h"
#include "LuxSaveHandler.h"
#include "LuxPlayerState.h"
#include "LuxEntity.h"
#include "LuxJournal.h"
#include "LuxConfigHandler.h"
#include "LuxSavedGame.h"
#include "LuxInsanityHandler.h"
#include "LuxHelpFuncs.h"
#include "LuxAreaNodes.h"
#include "LuxConfigHandler.h"
#include "LuxGlobalDataHandler.h"
#include "LuxInventory.h"
#include "LuxLoadScreenHandler.h"

#include "scene/RenderableContainer_DynBoxTree.h"

//Number of enemy state changes that are kept
#define kMaxAILogSize 10


//////////////////////////////////////////////////////////////////////////
// STATIC FUNCTIONS
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

static void LogMessageCallback(eLogOutputType aType, const char* asMessage)
{
    if (aType == eLogOutputType_Normal)
    {
        return;
    }

    gpBase->mpDebugHandler->AddErrorOrWarningMessage(aType, cString::To16Char(asMessage));
}

//-----------------------------------------------------------------------

static cColor GetLogMessageColor(eLogOutputType aType)
{
    switch(aType)
    {
    case eLogOutputType_Warning:
        return cColor(1, 0.75f, 0, 1);
    case eLogOutputType_Error:
    case eLogOutputType_FatalError:
        return cColor(1, 0.15f, 0.15f, 1);
    default:
        return cColor(1, 1);
    }
}

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// CONSTRUCTORS
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

cLuxDebugHandler::cLuxDebugHandler() : iLuxUpdateable("LuxDebugHandler")
{
    ///////////////////////////////
    //Setup GUI stuff
    mpGui = gpBase->mpEngine->GetGui();

    if(gpBase->mpConfigHandler->mbLoadDebugMenu)
    {
        mpGuiSkin = mpGui->CreateSkin("gui_default.skin");
    }
    else
    {
        mpGuiSkin = NULL;
    }

    mpGuiSet = mpGui->CreateSet("DebugHandler", mpGuiSkin);

    mpInspectMeshEntity = NULL;

    mpDebugWindow = NULL;
    mpScriptOutputWindow = NULL;
    mpScriptOutputFrame = NULL;

    mpCBPlayerStarts = NULL;
    mpCBInsanityEvents = NULL;

    msCurrentFilePath = _W("");

    mbWindowActive = false;

    mbFastForward = false;
    mpCBFastForward = NULL;

    mbShowAILog = false;
    mbShowFrameTiming = false;

    mbPositionAttachedProps = false;
    mfPropOffsetRotX = 0;
    mfPropOffsetRotY = 0;
    mfPropOffsetRotZ = 0;
    mfPropOffsetPosX = 0;
    mfPropOffsetPosY = 0;
    mfPropOffsetPosZ = 0;
}

//-----------------------------------------------------------------------

cLuxDebugHandler::~cLuxDebugHandler()
{
    SetLogMessageCallback(NULL);
}

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// PUBLIC METHODS
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

void cLuxDebugHandler::LoadUserConfig()
{
    ////////////////////
    // DEBUG!!!
    //cRendererDeferred::SetOcclusionTest(false);

    //////////////////////
    //Load from config
    mbShowFPS = gpBase->mpUserConfig->GetBool("Debug", "ShowFPS", true);
    mbProfilerKeyWasDown = false;
    mbShowSoundPlaying = gpBase->mpUserConfig->GetBool("Debug", "ShowSoundPlaying", true);
    mbShowPlayerInfo = gpBase->mpUserConfig->GetBool("Debug", "ShowPlayerInfo", true);
    mbShowEntityInfo = gpBase->mpUserConfig->GetBool("Debug", "ShowEntityInfo", true);
    mbShowDebugMessages = gpBase->mpUserConfig->GetBool("Debug", "ShowDebugMessages", true);
    mbShowErrorMessages = gpBase->mpUserConfig->GetBool("Debug", "ShowErrorsAndWarnings", false);
    mbShowFrameTiming = gpBase->mpUserConfig->GetBool("Debug", "ShowFrameTiming", false);
    mbShowAILog = gpBase->mpUserConfig->GetBool("Debug", "ShowAILog", false);
    mbScriptDebugOn = gpBase->mpUserConfig->GetBool("Debug", "ScriptDebugOn", false);
    mbInspectionMode = gpBase->mpUserConfig->GetBool("Debug", "InspectionMode", false);
    mbDisableFlashBacks = gpBase->mpUserConfig->GetBool("Debug", "DisableFlashBacks", false);
    mbDrawPhysics = gpBase->mpUserConfig->GetBool("Debug", "DrawPhysics", false);

    mbReloadFromCurrentPosition = gpBase->mpUserConfig->GetBool("Debug", "ReloadFromCurrentPosition", true);

    mbAllowQuickSave = gpBase->mpUserConfig->GetBool("Debug", "AllowQuickSave", false);

    /////////////////////////////////////////
    // Set callback for message
    SetLogMessageCallback(LogMessageCallback);

    //////////////////////
    //Create the debug window. This is called every time a profile is loaded, so remove the previous one first.
    DestroyGuiWindow();
    CreateGuiWindow();
}

void cLuxDebugHandler::SaveUserConfig()
{
    gpBase->mpUserConfig->SetBool("Debug", "ShowFPS", mbShowFPS);
    gpBase->mpUserConfig->SetBool("Debug", "ShowSoundPlaying", mbShowSoundPlaying);
    gpBase->mpUserConfig->SetBool("Debug", "ShowPlayerInfo", mbShowPlayerInfo);
    gpBase->mpUserConfig->SetBool("Debug", "ShowEntityInfo", mbShowEntityInfo);
    gpBase->mpUserConfig->SetBool("Debug", "ShowDebugMessages", mbShowDebugMessages);
    gpBase->mpUserConfig->SetBool("Debug", "ShowErrorsAndWarnings", mbShowErrorMessages);
    gpBase->mpUserConfig->SetBool("Debug", "ShowFrameTiming", mbShowFrameTiming);
    gpBase->mpUserConfig->SetBool("Debug", "ShowAILog", mbShowAILog);
    gpBase->mpUserConfig->SetBool("Debug", "ScriptDebugOn", mbScriptDebugOn);
    gpBase->mpUserConfig->SetBool("Debug", "InspectionMode", mbInspectionMode);
    gpBase->mpUserConfig->SetBool("Debug", "DisableFlashBacks", mbDisableFlashBacks);
    gpBase->mpUserConfig->SetBool("Debug", "DrawPhysics", mbDrawPhysics);

    gpBase->mpUserConfig->SetBool("Debug", "ReloadFromCurrentPosition", mbReloadFromCurrentPosition);

    gpBase->mpUserConfig->SetBool("Debug", "AllowQuickSave", mbAllowQuickSave);
}

//-----------------------------------------------------------------------

void cLuxDebugHandler::OnStart()
{
    //////////////////////
    //Init the gui
    gpBase->mpMapHandler->GetViewport()->AddGuiSet(mpGuiSet);
    mpGuiSet->SetActive(false);
}

//-----------------------------------------------------------------------


void cLuxDebugHandler::Reset()
{
    mbFirstUpdateOnMap = false;
    mpInspectMeshEntity = NULL;
    m_lstAiLogStrings.clear();
}

//-----------------------------------------------------------------------

static tString gsTemp;
static const char *GetSpaces(int alAmount)
{
    gsTemp.resize(alAmount, ' ');
    return gsTemp.c_str();
}

static void PrintContainerNode(iRenderableContainerNode *apNode, int alLevel)
{
    //apNode->UpdateBeforeUse();
    Log("%sNode %d Radius: %f Min: (%s) Max: (%s) Objects: %d\n",    GetSpaces(alLevel), apNode, apNode->GetRadius(),
        apNode->GetMin().ToString().c_str(),
        apNode->GetMax().ToString().c_str(),
        apNode->GetObjectNum());

    tRenderableList *pObjList = apNode->GetObjectList();
    tRenderableListIt objIt = pObjList->begin();
    for(; objIt != pObjList->end(); ++objIt)
    {
        iRenderable *pObject = *objIt;

        //Log("%s -> '%s'\n", GetSpaces(alLevel), pObject->GetName().c_str());
    }

    tRenderableContainerNodeList* pList = apNode->GetChildNodeList();
    tRenderableContainerNodeListIt it = pList->begin();
    for(; it != pList->end(); ++it)
    {
        PrintContainerNode(*it, alLevel + 1);
    }
}

//-----------------------------------------------------------------------

void cLuxDebugHandler::Update(double adFixedDelta)
{
    iCharacterBody *pCharBody = gpBase->mpPlayer->GetCharacterBody();

    if(mbFirstUpdateOnMap)// && mlTempCount>0)
    {
        mbFirstUpdateOnMap = false;

        //DEBUG:
        //gpBase->mpEngine->GetUpdater()->SetContainer("Journal");
        //gpBase->mpJournal->OpenNote(gpBase->mpJournal->GetNote(0));
        //gpBase->mpEngine->GetUpdater()->SetContainer("Inventory");

        cLuxMap *pMap = gpBase->mpMapHandler->GetCurrentMap();
        if(pMap)
        {
            iRenderableContainer *pContainer = pMap->GetWorld()->GetRenderableContainer(eWorldContainerType_Dynamic);
            //pContainer->UpdateBeforeRendering();
            //pContainer->GetRoot()->UpdateBeforeUse();
            //PrintContainerNode(pContainer->GetRoot(),0);
            //Log("Root objects: %d Root has childs: %d\n",pContainer->GetRoot()->GetObjectNum(), pContainer->GetRoot()->HasChildNodes()?1:0);
        }
    }
    mlTempCount++;

    //////////////////////////////
    if(mlTempCount > 30 && m_lstBatchMaps.empty() == false)
    {
        mlTempCount = 0;

        cLuxModelCache cache;
        cache.Create();

        tString sMap = m_lstBatchMaps.front();
        m_lstBatchMaps.pop_front();

        gpBase->Reset();
        gpBase->StartGame(sMap, "", "");

        cache.Destroy();
    }


    UpdateInspectionMeshEntity(adFixedDelta);
    UpdateMessages(adFixedDelta);
}

//-----------------------------------------------------------------------

void cLuxDebugHandler::OnMapEnter(cLuxMap *apMap)
{
    mbFirstUpdateOnMap = true;
    mlTempCount = 0;
    mpInspectMeshEntity = NULL;

    if(mpCBPlayerStarts)
    {
        mpCBPlayerStarts->ClearItems();
        mpCBPlayerStarts->SetSelectedItem(-1);
        cLuxMap *pMap = gpBase->mpMapHandler->GetCurrentMap();
        for(int i = 0; i < pMap->GetPlayerStartNodeNum(); ++i)
        {
            cLuxNode_PlayerStart *pNode = pMap->GetPlayerStartNode(i);

            mpCBPlayerStarts->AddItem(pNode->GetName());
        }
        if(pMap->GetPlayerStartNodeNum() > 0)
        {
            mpCBPlayerStarts->SetSelectedItem(0);
        }
    }
}

//-----------------------------------------------------------------------

void cLuxDebugHandler::OnMapLeave(cLuxMap *apMap)
{
    mpInspectMeshEntity = NULL;

    if(mpCBPlayerStarts)
    {
        mpCBPlayerStarts->ClearItems();
        mpCBPlayerStarts->SetSelectedItem(-1);
    }
}

//-----------------------------------------------------------------------

void cLuxDebugHandler::SetDebugWindowActive(bool abActive)
{
    if(gpBase->mpConfigHandler->mbLoadDebugMenu == false)
    {
        return;
    }

    mbWindowActive = abActive;

    //////////////////
    // Active
    if(abActive)
    {
        Log("-------- Debug window open!\n");
        mpGui->SetFocus(mpGuiSet);
        mpGuiSet->SetActive(true);
        gpBase->mpInputHandler->ChangeState(eLuxInputState_Debug);

        if(gpBase->mpConfigHandler->mbFullscreen == false)
        {
            gpBase->mpEngine->GetInput()->GetLowLevel()->LockInput(false);
            gpBase->mpEngine->GetInput()->GetLowLevel()->RelativeMouse(false);
        }
    }
    //////////////////
    // Disabled
    else
    {
        Log("-------- Debug window closed!\n");
        mpGui->SetFocus(NULL);
        mpGuiSet->SetActive(false);
        gpBase->mpInputHandler->ChangeState(eLuxInputState_Game);

        if(gpBase->mpConfigHandler->mbFullscreen == false)
        {
            gpBase->mpEngine->GetInput()->GetLowLevel()->LockInput(true);
            gpBase->mpEngine->GetInput()->GetLowLevel()->RelativeMouse(true);
        }
    }
}

//-----------------------------------------------------------------------

static tString PixelFormatToString(ePixelFormat aFormat)
{
    switch(aFormat)
    {
    case ePixelFormat_Unknown:
        return "Unknown";
    case ePixelFormat_Alpha:
        return "Alpha";
    case ePixelFormat_Luminance:
        return "Luminance";
    case ePixelFormat_LuminanceAlpha:
        return "LuminanceALpha";
    case ePixelFormat_RGB:
        return "RGB";
    case ePixelFormat_RGBA:
        return "RGBA";
    case ePixelFormat_BGR:
        return "BGR";
    case ePixelFormat_BGRA:
        return "BGRA";
    case ePixelFormat_DXT1:
        return "DXT1";
    case ePixelFormat_DXT2:
        return "DXT2";
    case ePixelFormat_DXT3:
        return "DXT3";
    case ePixelFormat_DXT4:
        return "DXT4";
    case ePixelFormat_DXT5:
        return "DXT5";
    case ePixelFormat_Depth16:
        return "Depth16";
    case ePixelFormat_Depth24:
        return "Depth24";
    case ePixelFormat_Depth32:
        return "Depth32";
    case ePixelFormat_Alpha16:
        return "Alpha16";
    case ePixelFormat_Luminance16:
        return "Luminance16";
    case ePixelFormat_LuminanceAlpha16:
        return "LuminanceAlpha16";
    case ePixelFormat_RGB16:
        return "RGB16";
    case ePixelFormat_RGBA16:
        return "RGBA16";
    case ePixelFormat_Alpha32:
        return "Alpha32";
    case ePixelFormat_Luminance32:
        return "Luminance32";
    case ePixelFormat_LuminanceAlpha32:
        return "LuminanceAlpha32";
    case ePixelFormat_RGB32:
        return "RGB32";
    case ePixelFormat_RGBA32:
        return "RGBA32";
    }
    return "Unknown";
}

void cLuxDebugHandler::OnDraw(double adFrameTime)
{
    ////////////////////
    // F8 turns the frame profiler on and off (reports go to the log)
    if(gpBase->mpConfigHandler->mbLoadDebugMenu || gpBase->mpConfigHandler->mbFrameProfiler)
    {
        bool bKeyDown = gpBase->mpEngine->GetInput()->GetKeyboard()->KeyIsDown(eKey_F8);
        if(bKeyDown && mbProfilerKeyWasDown == false)
        {
            cFrameProfiler::SetActive(!cFrameProfiler::IsActive());
            AddMessage(cFrameProfiler::IsActive() ? _W("Frame profiler ON, reports are written to the log") : _W("Frame profiler OFF"), false);
        }
        mbProfilerKeyWasDown = bKeyDown;
    }

    float fY = 5.0f;

    ////////////////////
    // FPS
    if(mbShowFPS)
    {
        gpBase->mpGameDebugSet->DrawFont(gpBase->mpDefaultFont, cVector3f(5, fY, 10), 14, cColor(1, 1),
                                         _W("FrameTime: %.1fms FPS: %.1f\n"), gpBase->mpEngine->GetAvgFrameTimeInMS(), gpBase->mpEngine->GetFPS());
        fY += 13.0f;
    }

    ////////////////////
    // Frame timing
    if(mbShowFrameTiming)
    {
        fY = DrawFrameTiming(fY);
    }

    ////////////////////
    // Light complexity
    if(cRendererDeferred::GetDebugRenderLightComplexity() || cRendererDeferred::GetDebugRenderOverdraw())
    {
        fY = DrawLightComplexity(fY);
    }

    ////////////////////
    // AI log
    if(mbShowAILog)
    {
        DrawAILog();
    }

    ////////////////////
    // Messages
    if(mbShowDebugMessages || mbShowErrorMessages)
    {
        float fY = gpBase->mpEngine->GetGraphics()->GetLowLevel()->GetScreenSizeFloat().y - 40;
        for(tLuxDebugMessageListIt it = mlstMessages.begin(); it != mlstMessages.end(); ++it)
        {
            cLuxDebugMessage& debugMessage = *it;

            //Keeps colored text readable on bright or similarly colored backgrounds
            if(debugMessage.mbShadow)
            {
                gpBase->mpGameDebugSet->DrawFont(debugMessage.msText, gpBase->mpDefaultFont, cVector3f(6, fY + 1, 9), 14, cColor(0, 1));
            }
            gpBase->mpGameDebugSet->DrawFont(debugMessage.msText, gpBase->mpDefaultFont, cVector3f(5, fY, 10), 14, debugMessage.mColor);
            fY -= 17;
        }
    }


    ////////////////////
    // Player Info
    if(mbShowPlayerInfo)
    {
        cLuxPlayer *pPlayer = gpBase->mpPlayer;
        iCharacterBody *pCharBody = pPlayer->GetCharacterBody();

        gpBase->mpGameDebugSet->DrawFont(gpBase->mpDefaultFont, cVector3f(5, fY, 10), 14, cColor(1, 1),
                                         _W("Position: %ls OnGround: %d Moved: %d Mass: %f ActiveSize: %d\n"), cString::To16Char(pCharBody->GetPosition().ToString()).c_str(),
                                         pCharBody->IsOnGround(), pCharBody->GetMovedLastUpdate(),
                                         pCharBody->GetMass(),
                                         pCharBody->GetActiveSize());
        fY += 15.0f;
        gpBase->mpGameDebugSet->DrawFont(gpBase->mpDefaultFont, cVector3f(5, fY, 10), 14, cColor(1, 1),
                                         _W("MoveSpeed: %f, %f (%f) Mul: %f AvgSpeed: %f\n"), pCharBody->GetMoveSpeed(eCharDir_Forward), pCharBody->GetMoveSpeed(eCharDir_Right),
                                         pCharBody->GetVelocity(gpBase->mpEngine->GetFixedDelta()).Length(),
                                         pPlayer->GetInteractionMoveSpeedMul(),
                                         pPlayer->GetAvgSpeed());
        fY += 15.0f;

        gpBase->mpGameDebugSet->DrawFont(gpBase->mpDefaultFont, cVector3f(5, fY, 10), 14, cColor(1, 1),
                                         _W("Climbing: %d\n"), pCharBody->IsClimbing());
        fY += 15.0f;

        if(pPlayer->GetCurrentMoveState() == eLuxMoveState_Normal)
        {
            cLuxMoveState_Normal *pMoveNormal = static_cast<cLuxMoveState_Normal *>(pPlayer->GetCurrentMoveStateData());
            gpBase->mpGameDebugSet->DrawFont(gpBase->mpDefaultFont, cVector3f(5, fY, 10), 14, cColor(1, 1),
                                             _W("Crouching: %d Running: %d MoveSpeedMul %f RunSpeedMul %f\n"), pMoveNormal->IsCrouching(), pMoveNormal->IsRunning(),
                                             pMoveNormal->GetMoveSpeedMul(), pMoveNormal->GetRunSpeedMul());
            fY += 15.0f;
        }

        gpBase->mpGameDebugSet->DrawFont(gpBase->mpDefaultFont, cVector3f(5, fY, 10), 14, cColor(1, 1),
                                         _W("ForceVel: %ls\n"), cString::To16Char(pCharBody->GetForceVelocity().ToString()).c_str());
        fY += 15.0f;
        //gpBase->mpGameDebugSet->DrawFont(gpBase->mpDefaultFont, cVector3f(5,fY,0),12,cColor(1,1),
        //                            _W("Force Vel: %ls\n"), cString::To16Char(pCharBody->GetForceVelocity().ToString()).c_str() );

        //fY+=13.0f;
        gpBase->mpGameDebugSet->DrawFont(gpBase->mpDefaultFont, cVector3f(5, fY, 10), 14, cColor(1, 1),
                                         _W("ExtLightLevel: %f NormalLightlevel: %f\n"), pPlayer->GetHelperLightLevel()->GetExtendedLightLevel(), pPlayer->GetHelperLightLevel()->GetNormalLightLevel() );
        fY += 15.0f;

        gpBase->mpGameDebugSet->DrawFont(gpBase->mpDefaultFont, cVector3f(5, fY, 10), 14, cColor(1, 1),
                                         _W("Health: %f Terror: %f\n"), pPlayer->GetHealth(), pPlayer->GetTerror() );
        fY += 15.0f;

        if(gpBase->IsMFP())
        {
            gpBase->mpGameDebugSet->DrawFont(gpBase->mpDefaultFont, cVector3f(5, fY, 10), 14, cColor(1, 1),
                                             _W("Infection: %.2f InfectionLevel: %d Tinderboxes: %d"), pPlayer->GetInfection(), pPlayer->GetInfectionLevel(), pPlayer->GetTinderboxes());
        }
        else
        {
            gpBase->mpGameDebugSet->DrawFont(gpBase->mpDefaultFont, cVector3f(5, fY, 10), 14, cColor(1, 1),
                                             _W("Oil: %f Sanity: %f Tinderboxes: %d"), pPlayer->GetLampOil(), pPlayer->GetSanity(), pPlayer->GetTinderboxes());
        }
        fY += 15.0f;


        //gpBase->mpGameDebugSet->DrawFont(gpBase->mpDefaultFont, cVector3f(5,fY,0),12,cColor(1,1),
        //                    _W("FlashbackCount: %f Pulse: %f"), pPlayer->GetFlashbackCount() , pPlayer->GetFlashbackPulseCount());
        //fY+=13.0f;

        gpBase->mpGameDebugSet->DrawFont(gpBase->mpDefaultFont, cVector3f(5, fY, 10), 14, cColor(1, 1),
                                         _W("State: %d\n"), pPlayer->GetCurrentState() );
        fY += 15.0f;

        tString sHandAnim = pPlayer->GetHands()->GetCurrentAnimation();
        cAnimationState *pAnim = pPlayer->GetHands()->GetHandsEntity()->GetAnimationStateFromName(sHandAnim);
        if(pAnim)
        {
            gpBase->mpGameDebugSet->DrawFont(gpBase->mpDefaultFont, cVector3f(5, fY, 10), 14, cColor(1, 1),
                                             _W("HandAnim: '%ls' Time: %f/%f\n"), cString::To16Char(sHandAnim).c_str(), pAnim->GetTimePosition(), pAnim->GetRelativeTimePosition() );
            fY += 15.0f;
        }


        eLuxMoveState moveState = pPlayer->GetCurrentMoveState();
        if(moveState == eLuxMoveState_Normal)
        {
            cLuxMoveState_Normal* pNormalMoveState = static_cast<cLuxMoveState_Normal *>(pPlayer->GetMoveStateData(moveState));

            float fBob = pNormalMoveState->GetHeadBobCount();
            gpBase->mpGameDebugSet->DrawFont(gpBase->mpDefaultFont, cVector3f(5, fY, 10), 14, cColor(1, 1),
                                             _W("HeadBob: %f cos: %f sin: %f\n"), fBob, cos(fBob), sin(fBob) );
            fY += 15.0f;
        }

        if(gpBase->IsMFP() == false)
        {
            gpBase->mpGameDebugSet->DrawFont(gpBase->mpDefaultFont, cVector3f(5, fY, 10), 14, cColor(1, 1),
                                             _W("Sanity Between event time: %f AtLowSanityCount: %f\n"), gpBase->mpInsanityHandler->GetNewEventCount(), pPlayer->GetHelperSanity()->GetAtLowSanityCount());
            fY += 15.0f;
        }

        ////////////////////
        // HARDMODE
        gpBase->mpGameDebugSet->DrawFont(gpBase->mpDefaultFont, cVector3f(5, fY, 10), 14, cColor(1, 1),
                                         _W("Hardcore mode: %d "), gpBase->mbHardMode);
        fY += 15.0f;

        fY = pPlayer->GetStateData(pPlayer->GetCurrentState())->DrawDebug(gpBase->mpGameDebugSet, gpBase->mpDefaultFont, fY);
    }

    ////////////////////
    // Entity Info
    if(mbShowEntityInfo)
    {
        cLuxMap *pMap = gpBase->mpMapHandler->GetCurrentMap();
        cLuxEntityIterator entIt = pMap->GetEntityIterator();
        while(entIt.HasNext())
        {
            iLuxEntity *pEntity = entIt.Next();

            if(pEntity->IsActive())
            {
                fY = pEntity->DrawDebug(gpBase->mpGameDebugSet, gpBase->mpDefaultFont, fY);
            }
        }
    }

    ////////////////////////
    // Sound playing
    if(mbShowSoundPlaying)
    {
        tStringVec vSoundNames;
        std::vector<cSoundEntry *> vEntries;

        cSoundHandler *pSoundHandler = gpBase->mpEngine->GetSound()->GetSoundHandler();
        cMusicHandler *pMusicHandler = gpBase->mpEngine->GetSound()->GetMusicHandler();

        //////////////////////////////
        //Music
        cMusicEntry *pMusic = pMusicHandler->GetCurrentSong();
        if(pMusic)
        {
            fY += 5.0f;
            iSoundChannel *pChannel = pMusic->mpStream;
            gpBase->mpGameDebugSet->DrawFont(gpBase->mpDefaultFont, cVector3f(5, fY, 10), 14, cColor(1, 1),
                                             _W("Music: '%ls' vol: %.2f playing: %d prio: %d elapsed: %.2f total time: %.2f %ls"),
                                             cString::To16Char(pChannel->GetData()->GetName()).c_str(),
                                             pChannel->GetVolume(),
                                             pChannel->IsPlaying(),
                                             pChannel->GetPriority(),
                                             pChannel->GetElapsedTime(),
                                             pChannel->GetTotalTime(),
                                             pChannel->IsBufferUnderrun() ? _W("*BUFFER UNDERRUN!*") : _W("")
                                            );
            fY += 15.0f;
        }

        //////////////////////////////
        //Sounds

        //Get names and entries
        tSoundEntryList *pEntryList = pSoundHandler->GetEntryList();
        for(tSoundEntryListIt it = pEntryList->begin(); it != pEntryList->end(); ++it)
        {
            cSoundEntry *pEntry = *it;
            iSoundChannel *pSound = pEntry->GetChannel();
            vSoundNames.push_back(pSound->GetData()->GetName());
            vEntries.push_back(pEntry);
        }

        //Draw number of sounds
        gpBase->mpGameDebugSet->DrawFont(gpBase->mpDefaultFont, cVector3f(5, fY, 10), 14, cColor(1, 1), _W("Num of sounds: %d"), vSoundNames.size());
        fY += 15.0f;

        //Iterate sound entries and names
        int lRow = 0, lCol = 0;
        for(int i = 0; i < (int)vSoundNames.size(); i++)
        {
            cSoundEntry *pEntry = vEntries[i];
            if(pEntry == NULL)
            {
                lRow = 4;
                lCol = 0;
                continue;
            }
            iSoundChannel* pChannel = pEntry->GetChannel();
            gpBase->mpGameDebugSet->DrawFont(gpBase->mpDefaultFont, cVector3f((float)lCol * 250, fY + (float)lRow * 15, 10), 14, cColor(1, 1),
                                             _W("%ls%ls%ls(%.2f)(%d) (%.2f/%.2f)"),
                                             cString::To16Char(vSoundNames[i]).c_str(),
                                             pChannel->GetData()->IsStream() ? _W("*st*") : _W(""),
                                             pChannel->IsBufferUnderrun() ? _W("BUFFER UNDERRUN!") : _W(""),
                                             pChannel->GetVolume(),
                                             pChannel->GetPriority(),
                                             pChannel->GetElapsedTime(),
                                             pChannel->GetTotalTime()
                                            );

            lCol++;
            if(lCol == 3)
            {
                lCol = 0;
                lRow++;
            }
        }
        if(vSoundNames.empty() == false)
        {
            fY += 15.0f * (lRow + 1);
        }
    }


    ////////////////////////
    // InspectMode
    if(mbInspectionMode && mpInspectMeshEntity)
    {
        cGuiSet *pSet = gpBase->mpGameDebugSet;

        /////////////////////////////
        // Add text for the mesh entity
        cMaterial *pMaterial = mpInspectMeshEntity->GetMaterial();
        pSet->DrawFont(gpBase->mpDefaultFont, cVector3f(5, fY, 10), 14, cColor(1, 1), _W("EntityName: '%ls'"), cString::To16Char(mpInspectMeshEntity->GetName()).c_str());
        fY += 15;

        pSet->DrawFont(gpBase->mpDefaultFont, cVector3f(5, fY, 10), 14, cColor(1, 1), _W("MaterialFile: '%ls'"), pMaterial->GetFullPath().c_str());
        fY += 15;

        pSet->DrawFont(gpBase->mpDefaultFont, cVector3f(5, fY, 10), 14, cColor(1, 1), _W("---------------------"));
        fY += 15;

        for(int i = 0; i < eMaterialTexture_LastEnum; ++i)
        {
            iTexture *pTex = pMaterial->GetTexture((eMaterialTexture)i);
            if(pTex == NULL)
            {
                continue;
            }

            float fMemSize = ((float)pTex->GetMemorySize()) / (1024 * 1024);

            pSet->DrawFont(gpBase->mpDefaultFont, cVector3f(5, fY, 10), 14, cColor(1, 1), _W(" %d size: %d x %d x %d mem: %.2fmb type: %ls file: '%ls'"),
                           i, pTex->GetSize().x, pTex->GetSize().y, pTex->GetSize().z, fMemSize,
                           cString::To16Char(PixelFormatToString(pTex->GetPixelFormat())).c_str(),
                           pTex->GetFullPath().c_str());
            fY += 15;
        }
    }
}


//-----------------------------------------------------------------------

void cLuxDebugHandler::RenderSolid(cRendererCallbackFunctions* apFunctions)
{
    if(mbInspectionMode && mpInspectMeshEntity)
    {
        apFunctions->SetBlendMode(eMaterialBlendMode_None);
        apFunctions->SetDepthTest(true);
        apFunctions->SetDepthWrite(false);

        apFunctions->SetMatrix(mpInspectMeshEntity->GetModelMatrix(NULL));
        apFunctions->DrawWireFrame(mpInspectMeshEntity->GetVertexBuffer(), cColor(1, 1, 1, 1));
        apFunctions->SetMatrix(NULL);
    }

    if(mbDrawPhysics)
    {
        gpBase->mpMapHandler->GetCurrentMap()->GetPhysicsWorld()->RenderDebugGeometry(apFunctions->GetLowLevelGfx(), cColor(0.5f));
    }
}

//-----------------------------------------------------------------------

void cLuxDebugHandler::AddErrorOrWarningMessage(eLogOutputType aType, const tWString& asText)
{
    if(mbShowErrorMessages == false)
    {
        return;
    }

    /////////////////////////////
    // Check if message exists
    for(tLuxDebugMessageListIt it = mlstMessages.begin(); it != mlstMessages.end(); ++it)
    {
        cLuxDebugMessage& debugMessage = *it;
        if(debugMessage.msText == asText)
        {
            return;
        }
    }

    /////////////////////////////
    // Add message
    cLuxDebugMessage debugMessage;
    debugMessage.mfCount = 4;
    debugMessage.msText = asText;
    debugMessage.mColor = GetLogMessageColor(aType);
    debugMessage.mbShadow = true;
    mlstMessages.push_front(debugMessage);

    if(mlstMessages.size() > 100)
    {
        mlstMessages.pop_back();
    }
}

//-----------------------------------------------------------------------

void cLuxDebugHandler::AddMessage(const tWString& asText, bool abCheckForDuplicates)
{
    if(mbShowDebugMessages == false)
    {
        return;
    }

    /////////////////////////////
    // Check if message exists
    if(abCheckForDuplicates)
    {
        for(tLuxDebugMessageListIt it = mlstMessages.begin(); it != mlstMessages.end(); ++it)
        {
            cLuxDebugMessage& debugMessage = *it;
            if(debugMessage.msText == asText)
            {
                return;
            }
        }
    }

    /////////////////////////////
    // Add message
    cLuxDebugMessage debugMessage;
    debugMessage.mfCount = 4;
    debugMessage.msText = asText;
    debugMessage.mColor = cColor(1, 1);
    debugMessage.mbShadow = false;
    mlstMessages.push_front(debugMessage);

    if(mlstMessages.size() > 100)
    {
        mlstMessages.pop_back();
    }
}

//-----------------------------------------------------------------------

void cLuxDebugHandler::AddAILogEntry(const tString& asText)
{
    m_lstAiLogStrings.push_front(asText);
    if((int)m_lstAiLogStrings.size() > kMaxAILogSize)
    {
        m_lstAiLogStrings.pop_back();
    }
}

//-----------------------------------------------------------------------

void cLuxDebugHandler::SetFastForward(bool abX)
{
    if(mbFastForward == abX)
    {
        return;
    }

    mbFastForward = abX;

    if(mpCBFastForward)
    {
        mpCBFastForward->SetChecked(mbFastForward, false);
    }

    gpBase->mpEngine->SetSpeedMul(mbFastForward ? 4.0 : 1.0);

    float fSoundSpeed = mbFastForward ? 4.0f : 1.0f;
    gpBase->mpEngine->GetSound()->GetSoundHandler()->SetMasterSpeedMul(fSoundSpeed);
    gpBase->mpEngine->GetSound()->GetMusicHandler()->SetSpeedMul(fSoundSpeed);
}

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// PRIVATE METHODS
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

float cLuxDebugHandler::DrawFrameTiming(float afY)
{
    cGuiSet *pSet = gpBase->mpGameDebugSet;
    const cTimeCounter& logicTime = gpBase->mpEngine->GetLogicTimeCounter();
    const cTimeCounter& renderTime = gpBase->mpEngine->GetRenderTimeCounter();

    float fTicksPerFrame = renderTime.GetCount() > 0 ? (float)logicTime.GetCount() / (float)renderTime.GetCount() : 0.0f;

    pSet->DrawFont(gpBase->mpDefaultFont, cVector3f(5, afY, 10), 14, cColor(1, 1),
                   _W("GameLogic: %.2fms (max %.2fms, %.1f ticks / frame) Rendering: %.2fms (max %.2fms)"),
                   logicTime.GetAverageMS(), logicTime.GetMaxMS(), fTicksPerFrame, renderTime.GetAverageMS(), renderTime.GetMaxMS());
    afY += 13.0f;

    pSet->DrawFont(gpBase->mpDefaultFont, cVector3f(5, afY, 10), 14, cColor(1, 1), _W("Draw Calls: %d"), iRenderer::GetDrawCalls());
    afY += 13.0f;

    float fTickLength = (float)(gpBase->mpEngine->GetFixedDelta() * 1000.0);
    float fTotalTime = logicTime.GetAverageMS() + renderTime.GetAverageMS();
    if(fTotalTime > fTickLength)
    {
        pSet->DrawFont(gpBase->mpDefaultFont, cVector3f(5, afY, 10), 14, cColor(1, 0.4f, 0.4f, 1),
                       _W("GameLogic + Rendering: %.1fms > %.1fms, some frames need more than one logic tick"), fTotalTime, fTickLength);
        afY += 13.0f;
    }

    return afY + 2.0f;
}

//-----------------------------------------------------------------------

float cLuxDebugHandler::DrawLightComplexity(float afY)
{
    cGuiSet *pSet = gpBase->mpGameDebugSet;
    cRendererDeferred *pRenderer = static_cast<cRendererDeferred *>(gpBase->mpMapHandler->GetViewport()->GetRenderer());

    if(pRenderer->GetDebugHeatMapAvailable() == false)
    {
        pSet->DrawFont(gpBase->mpDefaultFont, cVector3f(5, afY, 10), 14, cColor(1, 0.4f, 0.4f, 1),
                       _W("Light complexity and overdraw need the full light shader (LightShaderMode 1 in main_settings.cfg) and no Potato Mode"));
        afY += 15.0f;
    }

    if(cRendererDeferred::GetDebugRenderLightComplexity() == false)
    {
        return afY;
    }

    const tDebugLightComplexityVec& vLights = pRenderer->GetDebugLightComplexity();
    pSet->DrawFont(gpBase->mpDefaultFont, cVector3f(5, afY, 10), 14, cColor(1, 1), _W("Lights Visible: %d"), (int)vLights.size());
    afY += 13.0f;
    pSet->DrawFont(gpBase->mpDefaultFont, cVector3f(5, afY, 10), 14, cColor(1, 1), _W("Expensive Light(s):"));
    afY += 13.0f;

    //The most expensive ones are first
    for(size_t i = 0; i < vLights.size() && i < 20 && vLights[i].first >= 0.08f; ++i)
    {
        float fComplexity = vLights[i].first;

        //From green to red
        float fAmount = cMath::Min(1.0f, fComplexity * 1.5f);
        float fMul = 1.0f / cMath::Max(fAmount, 1.0f - fAmount);
        cColor color(fAmount * fMul, (1.0f - fAmount) * fMul, 0, 1);

        tWString sText = _W("- ") + cString::To16Char(vLights[i].second) + _W(" ") + cString::ToStringW(fComplexity, 3);
        pSet->DrawFont(sText, gpBase->mpDefaultFont, cVector3f(6, afY + 1, 9), 14, cColor(0, 1));
        pSet->DrawFont(sText, gpBase->mpDefaultFont, cVector3f(5, afY, 10), 14, color);
        afY += 13.0f;
    }

    return afY + 5.0f;
}

//-----------------------------------------------------------------------

void cLuxDebugHandler::DrawAILog()
{
    //Lower right half of the screen, the debug messages are to the left. The newest line is at the bottom.
    cVector2f vScreenSize = gpBase->mpEngine->GetGraphics()->GetLowLevel()->GetScreenSizeFloat();
    float fX = vScreenSize.x / 2;
    float fY = vScreenSize.y - 40;

    for(tStringListIt it = m_lstAiLogStrings.begin(); it != m_lstAiLogStrings.end(); ++it)
    {
        gpBase->mpGameDebugSet->DrawFont(cString::To16Char(*it), gpBase->mpDefaultFont, cVector3f(fX, fY, 10), 14, cColor(1, 1));
        fY -= 17;
    }
}

//-----------------------------------------------------------------------

static float gfMinT = 0;

//-----------------------------------------------------------------------

void cLuxDebugHandler::CheckLineObjectIntersection(iRenderable *apObject, const cVector3f& avStart, const cVector3f& avEnd, cBoundingVolume *apBV)
{
    cBoundingVolume *pObjectBV = apObject->GetBoundingVolume();

    if(cMath::CheckBVIntersection(*pObjectBV, *apBV) == false)
    {
        return;
    }

    float fT = 0;

    if(cMath::CheckPointInBVIntersection(avStart, *pObjectBV) == false)
    {
        if(cMath::CheckAABBLineIntersection(pObjectBV->GetMin(), pObjectBV->GetMax(), avStart, avEnd, NULL, &fT) == false)
        {
            return;
        }
        if(fT > gfMinT)
        {
            return;
        }
    }

    cMatrixf mtxInvModel = cMath::MatrixInverse(apObject->GetWorldMatrix());
    bool bIntersect = cMath::CheckLineTriVertexBufferIntersection(    avStart, avEnd, mtxInvModel, apObject->GetVertexBuffer(), NULL, &fT, NULL, true);
    if(bIntersect == false || fT > gfMinT)
    {
        return;
    }

    gfMinT = fT;
    mpInspectMeshEntity = static_cast<cSubMeshEntity *>(apObject);
}

//-----------------------------------------------------------------------

void cLuxDebugHandler::IterateRenderableNode(iRenderableContainerNode *apNode, const cVector3f& avStart, const cVector3f& avEnd, cBoundingVolume *apBV)
{
    apNode->UpdateBeforeUse();

    if(    apNode->GetParent() != NULL)
    {
        if(cMath::CheckAABBIntersection(apNode->GetMin(), apNode->GetMax(), apBV->GetMin(), apBV->GetMax()) == false)
        {
            return;
        }

        if(cMath::CheckPointInAABBIntersection(avStart, apNode->GetMin(), apNode->GetMax()) == false)
        {
            float fT = 0;
            if(cMath::CheckAABBLineIntersection(apNode->GetMin(), apNode->GetMax(), avStart, avEnd, NULL, &fT) == false)
            {
                return;
            }
            if(fT > gfMinT)
            {
                return;
            }
        }
    }

    /////////////////////////////
    //Iterate objects
    if(apNode->HasObjects())
    {
        tRenderableListIt it = apNode->GetObjectList()->begin();
        for(; it != apNode->GetObjectList()->end(); ++it)
        {
            iRenderable *pObject = *it;
            if(pObject->GetRenderType() != eRenderableType_SubMesh)
            {
                continue;
            }

            CheckLineObjectIntersection(pObject, avStart, avEnd, apBV);
        }
    }

    ////////////////////////
    //Iterate children
    if(apNode->HasChildNodes())
    {
        tRenderableContainerNodeListIt childIt = apNode->GetChildNodeList()->begin();
        for(; childIt != apNode->GetChildNodeList()->end(); ++childIt)
        {
            iRenderableContainerNode *pChildNode = *childIt;
            IterateRenderableNode(pChildNode, avStart, avEnd, apBV);
        }
    }
}

//-----------------------------------------------------------------------



void cLuxDebugHandler::UpdateInspectionMeshEntity(double adFixedDelta)
{
    if(mbInspectionMode == false)
    {
        return;
    }

    /////////////////////////////
    // Set up line
    cCamera *pCam = gpBase->mpPlayer->GetCamera();
    cVector3f vStart = pCam->GetPosition();
    cVector3f vEnd = vStart + pCam->GetForward() * 15;

    cBoundingVolume lineBV;
    lineBV.SetLocalMinMax(cMath::Vector3Min(vStart, vEnd), cMath::Vector3Max(vStart, vEnd));

    /////////////////////////////
    // Set up variables
    gfMinT = 9999.0f;
    mpInspectMeshEntity = NULL;

    /////////////////////////////
    // Get Containers
    cWorld *pWorld = gpBase->mpMapHandler->GetCurrentMap()->GetWorld();
    iRenderableContainer *pContainers[2] =
    {
        pWorld->GetRenderableContainer(eWorldContainerType_Dynamic),
        pWorld->GetRenderableContainer(eWorldContainerType_Static),
    };

    /////////////////////////////
    // Search nodes in containers
    for(int i = 0; i < 2; ++i)
    {
        pContainers[i]->UpdateBeforeRendering();
        IterateRenderableNode(pContainers[i]->GetRoot(), vStart, vEnd, &lineBV);
    }
}

//-----------------------------------------------------------------------

void cLuxDebugHandler::UpdateMessages(double adFixedDelta)
{
    for(tLuxDebugMessageListIt it = mlstMessages.begin(); it != mlstMessages.end();)
    {
        cLuxDebugMessage& debugMessage = *it;
        debugMessage.mfCount -= (float)adFixedDelta;
        if(debugMessage.mfCount <= 0)
        {
            it = mlstMessages.erase(it);
        }
        else
        {
            ++it;
        }
    }
}

//-----------------------------------------------------------------------

void cLuxDebugHandler::CreateScriptOutputWindow()
{
    if(gpBase->mpConfigHandler->mbLoadDebugMenu == false)
    {
        return;
    }

    //////////////////////////
    //Set up variables
    cWidgetCheckBox *pCheckBox = NULL;
    cWidgetButton *pButton = NULL;
    cWidgetComboBox *pComboBox = NULL;
    cWidgetLabel *pLabel = NULL;
    cWidgetGroup *pGroup = NULL;
    cWidgetSlider *pSlider = NULL;

    cVector3f vGroupPos = 0;
    cVector2f vGroupSize = 0;

    ///////////////////////////
    //Window
    //Make sure that all of it, with the button at the bottom, is on small screens too
    const cVector2f vScreenSize = mpGuiSet->GetVirtualSize();
    cVector2f vSize = cVector2f(cMath::Min(700.0f, vScreenSize.x - 20), cMath::Min(560.0f, vScreenSize.y - 20));
    cVector3f vPos = cVector3f(vScreenSize.x / 2 - vSize.x / 2, cMath::Min(50.0f, (vScreenSize.y - vSize.y) / 2), 10);
    mpScriptOutputWindow = mpGuiSet->CreateWidgetWindow(0, vPos, vSize, _W("Script output") );

    ///////////////////////////
    // Frame
    mpScriptOutputFrame = mpGuiSet->CreateWidgetFrame(cVector3f(10, 30, 1), vSize - cVector2f(20, 80), true, mpScriptOutputWindow, true, true);

    ///////////////////////////
    // Button
    vGroupSize = cVector2f(110, 30);
    vGroupPos = cVector3f(vSize.x / 2 - vGroupSize.x / 2, vSize.y - vGroupSize.y - 10, 1);
    pButton = mpGuiSet->CreateWidgetButton(vGroupPos, vGroupSize, _W("Close Window"), mpScriptOutputWindow);
    pButton->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(PressCloseScriptOutput));

    mpScriptOutputWindow->SetVisible(false);
    mpScriptOutputWindow->SetEnabled(false);
}

//-----------------------------------------------------------------------

void cLuxDebugHandler::CreateScriptOutputWindowText(const tWString& asOutput)
{
    if(gpBase->mpConfigHandler->mbLoadDebugMenu == false)
    {
        return;
    }

    //////////////////////////
    // Destroy all widgets
    if(mlstScriptOutputWidgets.size() > 0)
    {
        tWidgetListIt it = mlstScriptOutputWidgets.begin();
        for(; it != mlstScriptOutputWidgets.end(); ++it)
        {
            iWidget *pWidget = *it;

            mpGuiSet->DestroyWidget(pWidget);
        }
    }
    mlstScriptOutputWidgets.clear();


    //////////////////////////
    // Create text widgets
    cWidgetLabel *pLabel = NULL;
    iFontData *pFont = mpGuiSet->GetSkin()->GetFont(eGuiSkinFont_Default)->mpFont;

    cVector3f vGroupPos = cVector3f(5, 10, 1);
    cVector2f vGroupSize = cVector2f(200, 16);
    cVector2f vFontSize = 14;

    tWStringVec vRows;
    tWString sSepp = _W("\n");
    cString::GetStringVecW(asOutput, vRows, &sSepp);

    for(size_t i = 0; i < vRows.size(); ++i)
    {
        float fWidth = pFont->GetLength(vFontSize, vRows[i].c_str());

        pLabel = mpGuiSet->CreateWidgetLabel(vGroupPos, cVector2f(fWidth, vGroupSize.y), vRows[i], mpScriptOutputFrame);
        pLabel->SetDefaultFontSize(vFontSize);
        mlstScriptOutputWidgets.push_back(pLabel);

        vGroupPos.y += vFontSize.y + 2.0f;
    }
}

//-----------------------------------------------------------------------

void cLuxDebugHandler::DestroyGuiWindow()
{
    if(mpDebugWindow == NULL)
    {
        return;
    }

    //Closes any open combo box menu, while its widget still exists
    mpGuiSet->SetFocusedWidget(NULL);

    mpGuiSet->DestroyWidget(mpDebugWindow, true);
    mpGuiSet->DestroyWidget(mpScriptOutputWindow, true);

    //DestroyWidget does not clear the attention
    if(mpGuiSet->IsValidWidget(mpGuiSet->GetAttentionWidget()) == false)
    {
        mpGuiSet->SetAttentionWidget(NULL);
    }

    //These were all children of the windows
    mpDebugWindow = NULL;
    mpScriptOutputWindow = NULL;
    mpScriptOutputFrame = NULL;
    mlstScriptOutputWidgets.clear();
    mpCBPlayerStarts = NULL;
    mpCBInsanityEvents = NULL;
    mpCBFastForward = NULL;
}

//-----------------------------------------------------------------------

void cLuxDebugHandler::CreateGuiWindow()
{
    if(gpBase->mpConfigHandler->mbLoadDebugMenu == false)
    {
        return;
    }

    //////////////////////////
    //Set up variables
    cWidgetCheckBox *pCheckBox = NULL;
    cWidgetButton *pButton = NULL;
    cWidgetComboBox *pComboBox = NULL;
    cWidgetLabel *pLabel = NULL;
    cWidgetTab *pTab = NULL;
    cWidgetSlider *pSlider = NULL;

    ///////////////////////////
    //Window
    //One tab for each kind of option, so that it fits on small screens (512x384). The height is the one
    //needed by the longest tab, on even smaller screens the tabs get a scroll bar.
    const cVector3f vFirstPos = cVector3f(8, 8, 0.1f);
    const cVector2f vScreenSize = mpGuiSet->GetVirtualSize();

    cVector2f vWindowSize = cVector2f(330, 328);
    vWindowSize.y = cMath::Min(vWindowSize.y, vScreenSize.y - 20);
    cVector3f vWindowPos = cVector3f(vScreenSize.x - vWindowSize.x - 10, 10, 0);
    mpDebugWindow = mpGuiSet->CreateWidgetWindow(0, vWindowPos, vWindowSize, kTranslate("Debug", "Debug Toolbar") );

    cWidgetTabFrame *pTabFrame = mpGuiSet->CreateWidgetTabFrame(cVector3f(5, 30, 0.1f), vWindowSize - cVector2f(10, 38), _W(""), mpDebugWindow, false, true);

    cVector3f vPos = 0;
    cVector2f vSize = cVector2f(280, 18);

    //////////////////////////
    //Debug texts
    {
        pTab = pTabFrame->AddTab(kTranslate("Debug", "Debug texts"));
        vPos = vFirstPos;

        //Show FPS
        pCheckBox = mpGuiSet->CreateWidgetCheckBox(vPos, vSize, kTranslate("Debug", "Show FPS"), pTab);
        pCheckBox->SetChecked(mbShowFPS);
        pCheckBox->SetUserValue(0);
        pCheckBox->AddCallback(eGuiMessage_CheckChange, this, kGuiCallback(ChangeDebugText));
        vPos.y += 22;

        //Show frame timing
        pCheckBox = mpGuiSet->CreateWidgetCheckBox(vPos, vSize, kTranslate("Debug", "Show frame timing"), pTab);
        pCheckBox->SetChecked(mbShowFrameTiming, false);
        pCheckBox->SetUserValue(25);
        pCheckBox->AddCallback(eGuiMessage_CheckChange, this, kGuiCallback(ChangeDebugText));
        vPos.y += 22;

        //Show player info
        pCheckBox = mpGuiSet->CreateWidgetCheckBox(vPos, vSize, kTranslate("Debug", "Show player info"), pTab);
        pCheckBox->SetChecked(mbShowPlayerInfo);
        pCheckBox->SetUserValue(1);
        pCheckBox->AddCallback(eGuiMessage_CheckChange, this, kGuiCallback(ChangeDebugText));
        vPos.y += 22;

        //Show entity info
        pCheckBox = mpGuiSet->CreateWidgetCheckBox(vPos, vSize, kTranslate("Debug", "Show entity info"), pTab);
        pCheckBox->SetChecked(mbShowEntityInfo);
        pCheckBox->SetUserValue(2);
        pCheckBox->AddCallback(eGuiMessage_CheckChange, this, kGuiCallback(ChangeDebugText));
        vPos.y += 22;

        //Show sounds playing
        pCheckBox = mpGuiSet->CreateWidgetCheckBox(vPos, vSize, kTranslate("Debug", "Show sounds playing"), pTab);
        pCheckBox->SetChecked(mbShowSoundPlaying);
        pCheckBox->SetUserValue(3);
        pCheckBox->AddCallback(eGuiMessage_CheckChange, this, kGuiCallback(ChangeDebugText));
        vPos.y += 22;

        //Show debug messages
        pCheckBox = mpGuiSet->CreateWidgetCheckBox(vPos, vSize, kTranslate("Debug", "Show debug messages"), pTab);
        pCheckBox->SetChecked(mbShowDebugMessages);
        pCheckBox->SetUserValue(4);
        pCheckBox->AddCallback(eGuiMessage_CheckChange, this, kGuiCallback(ChangeDebugText));
        vPos.y += 22;

        //Show error messages
        pCheckBox = mpGuiSet->CreateWidgetCheckBox(vPos, vSize, kTranslate("Debug", "Show errors and warnings"), pTab);
        pCheckBox->SetChecked(mbShowErrorMessages);
        pCheckBox->SetUserValue(12);
        pCheckBox->AddCallback(eGuiMessage_CheckChange, this, kGuiCallback(ChangeDebugText));
        vPos.y += 22;

        //Show AI log
        pCheckBox = mpGuiSet->CreateWidgetCheckBox(vPos, vSize, kTranslate("Debug", "Show AI log"), pTab);
        pCheckBox->SetChecked(mbShowAILog, false);
        pCheckBox->SetUserValue(24);
        pCheckBox->AddCallback(eGuiMessage_CheckChange, this, kGuiCallback(ChangeDebugText));
        vPos.y += 22;
    }

    //////////////////////////
    //Rendering
    {
        pTab = pTabFrame->AddTab(kTranslate("Debug", "Rendering"));
        vPos = vFirstPos;

        //Inspection mode
        pCheckBox = mpGuiSet->CreateWidgetCheckBox(vPos, vSize, kTranslate("Debug", "Inspection mode"), pTab);
        pCheckBox->SetChecked(mbInspectionMode);
        pCheckBox->SetUserValue(5);
        pCheckBox->AddCallback(eGuiMessage_CheckChange, this, kGuiCallback(ChangeDebugText));
        vPos.y += 22;

        //Occlusion culling
        pCheckBox = mpGuiSet->CreateWidgetCheckBox(vPos, vSize, kTranslate("Debug", "Occlusion Culling"), pTab);
        pCheckBox->SetChecked(gpBase->mpMapHandler->GetViewport()->GetRenderSettings()->mbUseOcclusionCulling);
        pCheckBox->SetUserValue(6);
        pCheckBox->AddCallback(eGuiMessage_CheckChange, this, kGuiCallback(ChangeDebugText));
        vPos.y += 22;

        //Physics debug drawing
        pCheckBox = mpGuiSet->CreateWidgetCheckBox(vPos, vSize, kTranslate("Debug", "Draw physics debug"), pTab);
        pCheckBox->SetChecked(mbDrawPhysics);
        pCheckBox->SetUserValue(11);
        pCheckBox->AddCallback(eGuiMessage_CheckChange, this, kGuiCallback(ChangeDebugText));
        vPos.y += 22;

        //Render interpolation
        pCheckBox = mpGuiSet->CreateWidgetCheckBox(vPos, vSize, kTranslate("Debug", "Render interpolation"), pTab);
        pCheckBox->SetChecked(cRenderInterpolation::IsEnabled(), false);
        pCheckBox->SetUserValue(30);
        pCheckBox->AddCallback(eGuiMessage_CheckChange, this, kGuiCallback(ChangeDebugText));
        vPos.y += 22;

        //Show the G-buffer textures
        pCheckBox = mpGuiSet->CreateWidgetCheckBox(vPos, vSize, kTranslate("Debug", "Show G-buffer"), pTab);
        pCheckBox->SetChecked(cRendererDeferred::GetDebugRenderFrameBuffers(), false);
        pCheckBox->SetUserValue(15);
        pCheckBox->AddCallback(eGuiMessage_CheckChange, this, kGuiCallback(ChangeDebugText));
        vPos.y += 22;

        //Show how expensive the lights are
        pCheckBox = mpGuiSet->CreateWidgetCheckBox(vPos, vSize, kTranslate("Debug", "Show light complexity"), pTab);
        pCheckBox->SetChecked(cRendererDeferred::GetDebugRenderLightComplexity(), false);
        pCheckBox->SetUserValue(31);
        pCheckBox->AddCallback(eGuiMessage_CheckChange, this, kGuiCallback(ChangeDebugText));
        vPos.y += 22;

        //Show translucent overdraw
        pCheckBox = mpGuiSet->CreateWidgetCheckBox(vPos, vSize, kTranslate("Debug", "Show overdraw"), pTab);
        pCheckBox->SetChecked(cRendererDeferred::GetDebugRenderOverdraw(), false);
        pCheckBox->SetUserValue(32);
        pCheckBox->AddCallback(eGuiMessage_CheckChange, this, kGuiCallback(ChangeDebugText));
        vPos.y += 22;

        //Resource logging
        pCheckBox = mpGuiSet->CreateWidgetCheckBox(vPos, vSize, kTranslate("Debug", "Resource Logging"), pTab);
        pCheckBox->SetChecked(iResourceBase::GetLogCreateAndDelete(), false);
        pCheckBox->SetUserValue(7);
        pCheckBox->AddCallback(eGuiMessage_CheckChange, this, kGuiCallback(ChangeDebugText));
        vPos.y += 22;

        //Print Container debug info
        pButton = mpGuiSet->CreateWidgetButton(vPos, vSize, kTranslate("Debug", "Print Container Debug Info"), pTab);
        pButton->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(PressPrinfContDebugInfo));
        vPos.y += 22;

        //Rebuild dyn contianer
        pButton = mpGuiSet->CreateWidgetButton(vPos, vSize, kTranslate("Debug", "Rebuild Dyn Container"), pTab);
        pButton->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(PressRebuildDynCont));
        vPos.y += 22;
    }

    //////////////////////////
    //Map
    {
        pTab = pTabFrame->AddTab(kTranslate("Debug", "Map"));
        vPos = vFirstPos;

        pButton = mpGuiSet->CreateWidgetButton(vPos, vSize, kTranslate("Debug", "Load Map"), pTab);
        pButton->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(PressLoadWorld));
        vPos.y += 22;

        pButton = mpGuiSet->CreateWidgetButton(vPos, vSize, kTranslate("Debug", "Recompile Script and Lang"), pTab);
        pButton->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(PressRecompileScript));
        vPos.y += 22;

        pCheckBox = mpGuiSet->CreateWidgetCheckBox(vPos, vSize, kTranslate("Debug", "Reload from current pos"), pTab);
        pCheckBox->SetChecked(mbReloadFromCurrentPosition, false);
        pCheckBox->SetUserValue(8);
        pCheckBox->AddCallback(eGuiMessage_CheckChange, this, kGuiCallback(ChangeDebugText));
        vPos.y += 22;

        pCheckBox = mpGuiSet->CreateWidgetCheckBox(vPos, vSize, kTranslate("Debug", "Fast Physics Load"), pTab);
        pCheckBox->SetChecked(gpBase->mpConfigHandler->mbFastPhysicsLoad, false);
        pCheckBox->SetUserValue(9);
        pCheckBox->AddCallback(eGuiMessage_CheckChange, this, kGuiCallback(ChangeDebugText));
        vPos.y += 22;

        pButton = mpGuiSet->CreateWidgetButton(vPos, vSize, kTranslate("Debug", "Reload Map"), pTab);
        pButton->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(PressLevelReload));
        vPos.y += 22;

        pButton = mpGuiSet->CreateWidgetButton(vPos, vSize, kTranslate("Debug", "Quick Map Reload (F2)"), pTab);
        pButton->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(PressQuickLevelReload));
        vPos.y += 22;

        pButton = mpGuiSet->CreateWidgetButton(vPos, vSize, kTranslate("Debug", "Test Change Map Save"), pTab);
        pButton->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(PressTestChangeMapSave));
        vPos.y += 22;

        pButton = mpGuiSet->CreateWidgetButton(vPos, vSize, kTranslate("Debug", "Teleport to start pos"), pTab);
        pButton->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(PressTelportPlayer));
        vPos.y += 22;

        mpCBPlayerStarts = mpGuiSet->CreateWidgetComboBox(vPos, vSize, kTranslate("Debug", "None"), pTab);
        mpCBPlayerStarts->SetSelectedItem(-1);
        vPos.y += 26; //Combo boxes are a bit higher than the size they are given

        pButton = mpGuiSet->CreateWidgetButton(vPos, vSize, kTranslate("Debug", "Map Batch"), pTab);
        pButton->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(PressBatchLoad));
        vPos.y += 22;
    }

    //////////////////////////
    //Game
    {
        pTab = pTabFrame->AddTab(kTranslate("Debug", "Game"));
        vPos = vFirstPos;

        pCheckBox = mpGuiSet->CreateWidgetCheckBox(vPos, vSize, kTranslate("Debug", "Disable Flashbacks"), pTab);
        pCheckBox->SetChecked(mbDisableFlashBacks, false);
        pCheckBox->SetUserValue(10);
        pCheckBox->AddCallback(eGuiMessage_CheckChange, this, kGuiCallback(ChangeDebugText));
        vPos.y += 22;

        //There are no insanity effects in A Machine for Pigs
        if(gpBase->IsMFP() == false)
        {
            pButton = mpGuiSet->CreateWidgetButton(vPos, vSize, kTranslate("Debug", "Reload Insanity Effects"), pTab);
            pButton->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(PressReloadInsanityEffect));
            vPos.y += 22;

            pButton = mpGuiSet->CreateWidgetButton(vPos, vSize, kTranslate("Debug", "Start Insanity Effect"), pTab);
            pButton->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(PressStartInsanityEffect));
            vPos.y += 22;

            mpCBInsanityEvents = mpGuiSet->CreateWidgetComboBox(vPos, vSize, _W(""), pTab);
            for(int i = 0; i < gpBase->mpInsanityHandler->GetEventNum(); ++i)
            {
                iLuxInsanityEvent *pEvent = gpBase->mpInsanityHandler->GetEvent(i);
                mpCBInsanityEvents->AddItem(pEvent->GetName());
            }
            if(gpBase->mpInsanityHandler->GetEventNum() > 0)
            {
                mpCBInsanityEvents->SetSelectedItem(0);
            }
            vPos.y += 26; //Combo boxes are a bit higher than the size they are given
        }

        mpCBFastForward = mpGuiSet->CreateWidgetCheckBox(vPos, vSize, kTranslate("Debug", "Fast Forward (F3)"), pTab);
        mpCBFastForward->SetChecked(mbFastForward, false);
        mpCBFastForward->AddCallback(eGuiMessage_CheckChange, this, kGuiCallback(ChangeDebugText));
        mpCBFastForward->SetUserValue(17);
        vPos.y += 22;

        //Enable fly camera
        pCheckBox = mpGuiSet->CreateWidgetCheckBox(vPos, vSize, kTranslate("Debug", "Fly camera"), pTab);
        pCheckBox->SetChecked(false);
        pCheckBox->SetUserValue(13);
        pCheckBox->AddCallback(eGuiMessage_CheckChange, this, kGuiCallback(ChangeDebugText));
        vPos.y += 22;

        //Set fly camera speed
        pSlider = mpGuiSet->CreateWidgetSlider(eWidgetSliderOrientation_Horizontal, vPos, vSize, 100, pTab, ("Fly camera speed"));
        pSlider->SetValue(10, false);
        pSlider->SetUserValue(14);
        pSlider->AddCallback(eGuiMessage_SliderMove, this, kGuiCallback(ChangeDebugText));
        vPos.y += 22;

        //Place all attached props with the values below, to find the ones to use in AttachPropToProp
        pCheckBox = mpGuiSet->CreateWidgetCheckBox(vPos, vSize, kTranslate("Debug", "Position attached props"), pTab);
        pCheckBox->SetChecked(mbPositionAttachedProps, false);
        pCheckBox->SetUserValue(16);
        pCheckBox->AddCallback(eGuiMessage_CheckChange, this, kGuiCallback(ChangeDebugText));
        vPos.y += 22;

        CreatePropOffsetBoxes(vPos, pTab, kTranslate("Debug", "Position"), 18);
        vPos.y += 28;
        CreatePropOffsetBoxes(vPos, pTab, kTranslate("Debug", "Rotation"), 21);
        vPos.y += 28;
    }

    //////////////////////////
    // Script output window
    CreateScriptOutputWindow();
}

//-----------------------------------------------------------------------

void cLuxDebugHandler::CreatePropOffsetBoxes(const cVector3f& avPos, iWidget *apParent, const tWString& asText, int alFirstUserValue)
{
    cWidgetLabel *pLabel = mpGuiSet->CreateWidgetLabel(avPos + cVector3f(0, 4, 0), cVector2f(75, 18), asText, apParent);

    //The same order as the user values in ChangeDebugText
    const float vValues[6] = {mfPropOffsetPosX, mfPropOffsetPosY, mfPropOffsetPosZ, mfPropOffsetRotX, mfPropOffsetRotY, mfPropOffsetRotZ};
    bool bRotation = alFirstUserValue == 21;

    for(int i = 0; i < 3; ++i)
    {
        cWidgetTextBox *pTextBox = mpGuiSet->CreateWidgetTextBox(avPos + cVector3f(80.0f + 68.0f * (float)i, 0, 0), cVector2f(64, 25), _W("0"), apParent,
                                   eWidgetTextBoxInputType_Numeric, bRotation ? 5.0f : 0.1f, true);
        pTextBox->SetDecimals(4);
        pTextBox->SetNumericValue(vValues[alFirstUserValue - 18 + i]);
        pTextBox->SetUserValue(alFirstUserValue + i);
        pTextBox->AddCallback(eGuiMessage_TextChange, this, kGuiCallback(ChangeDebugText));
    }
}

//-----------------------------------------------------------------------

void cLuxDebugHandler::ShowScriptOutputWindow(const tWString& asName, const tString& asText)
{
    CreateScriptOutputWindowText(cString::To16Char(asText));

    mpScriptOutputWindow->SetText(kTranslate("Debug", "Script output for") + _W(": ") + asName);
    mpScriptOutputWindow->SetEnabled(true);
    mpScriptOutputWindow->SetVisible(true);
}

//-----------------------------------------------------------------------


bool cLuxDebugHandler::RecompileScript()
{
    cLuxMap *pMap = gpBase->mpMapHandler->GetCurrentMap();

    tString sOutput;
    if(pMap->RecompileScript(&sOutput) == false)
    {
        ShowScriptOutputWindow(kTranslate("Debug", "Map"), sOutput);
        return false;
    }
    if(gpBase->mpInventory->RecompileScript(&sOutput) == false)
    {
        ShowScriptOutputWindow(kTranslate("Debug", "Inventory"), sOutput);
        return false;
    }
    if(gpBase->mpGlobalDataHandler->RecompileScript(&sOutput) == false)
    {
        ShowScriptOutputWindow(kTranslate("Debug", "Global"), sOutput);
        return false;
    }

    return true;
}

void cLuxDebugHandler::ReloadTranslations()
{
    gpBase->mpEngine->GetResources()->ClearTranslations();
    gpBase->LoadLanguage(gpBase->msCurrentLanguage, true);
}

//-----------------------------------------------------------------------

void cLuxDebugHandler::ReloadMap()
{
    ///////////////////
    // Reload all resources
    gpBase->LoadResourceDirs();

    ///////////////////
    // Reload all lang files
    ReloadTranslations();

    ///////////////////
    //Script
    if(RecompileScript() == false)
    {
        return;
    }

    ///////////////////
    // Stop music
    gpBase->mpEngine->GetSound()->GetMusicHandler()->Stop(10);

    ///////////////////
    //Get char variables
    iCharacterBody *pCharBody = gpBase->mpPlayer->GetCharacterBody();
    cVector3f vPlayerPos = pCharBody->GetPosition();
    cCamera *pCam = gpBase->mpPlayer->GetCamera();
    cVector3f vCameraAngles = cVector3f(pCam->GetPitch(), pCam->GetYaw(), 0);

    ///////////////////
    //Reload map
    tString sMapFile = gpBase->mpMapHandler->GetCurrentMap()->GetFileName();
    gpBase->Reset();

    gpBase->mpEngine->GetResources()->GetSoundManager()->DestroyUnused(0);
    gpBase->mpEngine->GetResources()->GetParticleManager()->DestroyUnused(0);
    gpBase->mpEngine->GetResources()->GetSoundEntityManager()->DestroyUnused(0);

    gpBase->StartGame(sMapFile, "", "");

    ///////////////////
    //Set char variables
    if(mbReloadFromCurrentPosition)
    {
        pCharBody = gpBase->mpPlayer->GetCharacterBody();
        pCam = gpBase->mpPlayer->GetCamera();

        pCam->SetPitch(vCameraAngles.x);
        pCam->SetYaw(vCameraAngles.y);
        pCam->SetRoll(vCameraAngles.z);
        pCharBody->SetPosition(vPlayerPos);
        pCharBody->SetYaw(pCam->GetYaw());
    }
}

//-----------------------------------------------------------------------

void cLuxDebugHandler::QuickReloadMap()
{
    ///////////////////
    // Save cache of all entity meshes
    cLuxModelCache cache;
    cache.Create();


    ///////////////////
    // Reload
    ReloadMap();

    ///////////////////
    // Destroy mesh and animation cache
    cache.Destroy();
}

//-----------------------------------------------------------------------

void cLuxDebugHandler::TestChangeMapSave()
{
    gpBase->mpLoadScreenHandler->DrawMenuScreen(true);

    ///////////////////
    //Get char variables
    iCharacterBody *pCharBody = gpBase->mpPlayer->GetCharacterBody();
    cVector3f vPlayerPos = pCharBody->GetPosition();
    cCamera *pCam = gpBase->mpPlayer->GetCamera();
    cVector3f vCameraAngles = cVector3f(pCam->GetPitch(), pCam->GetYaw(), 0);

    ///////////////////
    // Save cache of all entity meshes
    cLuxModelCache cache;
    cache.Create();

    cLuxSavedGameMapCollection *pSavedMaps = gpBase->mpMapHandler->GetSavedMapCollection();
    cLuxMap *pMap = gpBase->mpMapHandler->GetCurrentMap();
    tString sMapFile = pMap->GetFileName();

    pSavedMaps->SaveMap(pMap);

    //No need to call destroy or leave, as this in done in destroy!
    gpBase->mpMapHandler->DestroyMap(pMap, false);

    //Save, reset, and the load the saved maps so the saved data format is tested too!
    tWString sFile = _W("_debug_test_change_map.save");
    cSerializeClass::SaveToFile(pSavedMaps, sFile, "SavedMaps");
    pSavedMaps->Reset();
    cSerializeClass::LoadFromFile(pSavedMaps, sFile);

    pMap = gpBase->mpMapHandler->LoadMap(sMapFile, true);

    gpBase->mpMapHandler->SetCurrentMap(pMap, false, false, "");

    pSavedMaps->LoadMap(pMap);

    pMap->RunCallback("OnEnter", cScriptArgs(), false);

    ///////////////////
    // Destroy mesh and animation cache
    cache.Destroy();

    ///////////////////
    //Set char variables
    if(mbReloadFromCurrentPosition)
    {
        pCharBody = gpBase->mpPlayer->GetCharacterBody();
        pCam = gpBase->mpPlayer->GetCamera();

        pCam->SetPitch(vCameraAngles.x);
        pCam->SetYaw(vCameraAngles.y);
        pCam->SetRoll(vCameraAngles.z);
        pCharBody->SetPosition(vPlayerPos);
        pCharBody->SetYaw(pCam->GetYaw());
    }
}

//-----------------------------------------------------------------------

void cLuxDebugHandler::LoadBatchLoadFile(const tWString& asFilePath)
{
    tString sFileData;
    unsigned int lFileSize = cPlatform::GetFileSize(asFilePath);
    sFileData.resize(lFileSize);
    cPlatform::CopyFileToBuffer(asFilePath, &sFileData[0], lFileSize);

    tStringVec vStrings;
    cString::GetStringVec(sFileData, vStrings);

    m_lstBatchMaps.clear();
    for(size_t i = 0; i < vStrings.size(); ++i)
    {
        m_lstBatchMaps.push_back(vStrings[i]);
    }
}

//-----------------------------------------------------------------------

void cLuxDebugHandler::DrawDynamicContainerDebugInfo()
{
    iRenderableContainer* pDynContainer = gpBase->mpMapHandler->GetCurrentMap()->GetWorld()->GetRenderableContainer(eWorldContainerType_Dynamic);
    pDynContainer->UpdateBeforeRendering();

    ////////////////////////////////////////
    // Dynamic container output
    Log("---------- BEGIN DYNAMIC CONTAINER OUTPUT ---------------\n");

    OutputContainerContentsRec(pDynContainer->GetRoot(), 0);

    Log("---------- END DYNAMIC CONTAINER OUTPUT ---------------\n");

    ////////////////////////////////////////
    // Dynamic container bugs
    Log("---------- BEGIN CHECK DYNAMIC BUGS ---------------\n");

    CheckDynamicContainerBugsRec(pDynContainer->GetRoot(), 0);

    Log("---------- STOP CHECK DYNAMIC BUGS ---------------\n");
}


//-----------------------------------------------------------------------

static tString GetTab(int alLevel)
{
    tString sOutput = "";
    for(int i = 0; i < alLevel; ++i)
    {
        sOutput += "\t";
    }
    return sOutput;
}

void cLuxDebugHandler::OutputContainerContentsRec(iRenderableContainerNode *apNode, int alLevel)
{
    ///////////////////////////////////////
    //Make sure node is updated
    //apNode->UpdateBeforeUse(); <- skip this as it might remove any bug otherwise (as it changes stuff from how it was rendered)

    Log("%s-- Node %d AABB: (%s)-(%s)  ------\n", GetTab(alLevel).c_str(), apNode, apNode->GetMin().ToString().c_str(), apNode->GetMax().ToString().c_str());

    /////////////////////////////
    //Iterate objects
    if(apNode->HasObjects())
    {
        Log("%sObjects:\n", GetTab(alLevel).c_str());
        tRenderableListIt it = apNode->GetObjectList()->begin();
        for(; it != apNode->GetObjectList()->end(); ++it)
        {
            iRenderable *pObject = *it;
            cBoundingVolume *pBV = pObject->GetBoundingVolume();

            Log("%s %s (%s) AABB: (%s)-(%s)\n", GetTab(alLevel).c_str(), pObject->GetName().c_str(), pObject->GetEntityType().c_str(),
                pBV->GetMin().ToString().c_str(), pBV->GetMax().ToString().c_str());
        }
    }

    ////////////////////////
    //Iterate children
    if(apNode->HasChildNodes())
    {
        tRenderableContainerNodeListIt childIt = apNode->GetChildNodeList()->begin();
        for(; childIt != apNode->GetChildNodeList()->end(); ++childIt)
        {
            iRenderableContainerNode *pChildNode = *childIt;
            OutputContainerContentsRec(pChildNode, alLevel + 1);
        }
    }

    Log("%s--------\n", GetTab(alLevel).c_str());
}

//-----------------------------------------------------------------------

static bool CheckEntityInsideBox(iEntity3D *apEntity, const cVector3f&avMin, const cVector3f &avMax)
{
    cBoundingVolume *pBV = apEntity->GetBoundingVolume();
    const cVector3f& vEntMin = pBV->GetMin();
    const cVector3f& vEntMax = pBV->GetMin();

    const float fOffset = 0.001f;

    if(vEntMin.x + fOffset < avMin.x)
    {
        return false;
    }
    if(vEntMin.y + fOffset < avMin.y)
    {
        return false;
    }
    if(vEntMin.z + fOffset < avMin.z)
    {
        return false;
    }

    if(vEntMax.x - fOffset > avMax.x)
    {
        return false;
    }
    if(vEntMax.y - fOffset > avMax.y)
    {
        return false;
    }
    if(vEntMax.z - fOffset > avMax.z)
    {
        return false;
    }

    return true;
}

static cVector3f GetOutSideAmount(iEntity3D *apEntity, const cVector3f&avMin, const cVector3f &avMax)
{
    cBoundingVolume *pBV = apEntity->GetBoundingVolume();
    const cVector3f& vEntMin = pBV->GetMin();
    const cVector3f& vEntMax = pBV->GetMin();

    cVector3f vAmount(0);

    if(vEntMin.x - 0.001f < avMin.x)
    {
        vAmount.x = vEntMin.x - avMin.x;
    }
    if(vEntMin.y - 0.001f < avMin.y)
    {
        vAmount.y = vEntMin.y - avMin.y;
    }
    if(vEntMin.z - 0.001f < avMin.z)
    {
        vAmount.z = vEntMin.z - avMin.z;
    }

    if(vEntMax.x + 0.001f > avMax.x)
    {
        vAmount.x = vEntMax.x - avMax.x;
    }
    if(vEntMax.y + 0.001f > avMax.y)
    {
        vAmount.y = vEntMax.y - avMax.y;
    }
    if(vEntMax.z + 0.001f > avMax.z)
    {
        vAmount.z = vEntMax.z - avMax.z;
    }

    return vAmount;
}

void cLuxDebugHandler::CheckDynamicContainerBugsRec(iRenderableContainerNode *apNode, int alLevel)
{
    ///////////////////////////////////////
    //Make sure node is updated
    apNode->UpdateBeforeUse();

    //Log("%s-- Node %d ------\n",GetTab(alLevel).c_str(), apNode);

    cVector3f vBoxMin = 9999999.f;
    cVector3f vBoxMax = -9999999.f;

    /////////////////////////////
    //Iterate objects
    if(apNode->HasObjects())
    {
        tRenderableListIt it = apNode->GetObjectList()->begin();
        for(; it != apNode->GetObjectList()->end(); ++it)
        {
            iRenderable *pObject = *it;
            cBoundingVolume *pBV = pObject->GetBoundingVolume();

            cMath::ExpandAABB(vBoxMin, vBoxMax, pBV->GetMin(), pBV->GetMax());

            iRenderableContainerNode *pCheckNode = apNode;
            int lLevel = 0;
            while(pCheckNode && pCheckNode->GetParent())
            {
                if(CheckEntityInsideBox(pObject, pCheckNode->GetMin(), pCheckNode->GetMax()) == false)
                {
                    Log(" Object: '%s' is outside node %d AABB Amount: %s!\n", pObject->GetName().c_str(), lLevel, GetOutSideAmount(pObject, pCheckNode->GetMin(), pCheckNode->GetMax()).ToString().c_str());
                    break;
                }
                ++lLevel;
                pCheckNode = pCheckNode->GetParent();
            }
        }
    }

    ////////////////////////
    //Iterate children
    if(apNode->HasChildNodes())
    {
        tRenderableContainerNodeListIt childIt = apNode->GetChildNodeList()->begin();
        for(; childIt != apNode->GetChildNodeList()->end(); ++childIt)
        {
            iRenderableContainerNode *pChildNode = *childIt;
            CheckDynamicContainerBugsRec(pChildNode, alLevel + 1);
        }
    }
}

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// GUI CALLBACKS
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

bool cLuxDebugHandler::ChangeDebugText(iWidget* apWidget, const cGuiMessageData& aData)
{
    int lNum = apWidget->GetUserValue();
    bool bActive = aData.mlVal == 1;

    if(lNum == 0)
    {
        mbShowFPS = bActive;
    }
    else if(lNum == 1)
    {
        mbShowPlayerInfo = bActive;
    }
    else if(lNum == 2)
    {
        mbShowEntityInfo = bActive;
    }
    else if(lNum == 3)
    {
        mbShowSoundPlaying = bActive;
    }
    else if(lNum == 4)
    {
        mbShowDebugMessages = bActive;
    }
    else if(lNum == 5)
    {
        mbInspectionMode = bActive;
    }
    else if(lNum == 6)
    {
        gpBase->mpMapHandler->GetViewport()->GetRenderSettings()->mbUseOcclusionCulling = bActive;
    }
    else if(lNum == 7)
    {
        iResourceBase::SetLogCreateAndDelete(bActive);
    }
    else if(lNum == 8)
    {
        mbReloadFromCurrentPosition = bActive;
    }
    else if(lNum == 9)
    {
        gpBase->mpConfigHandler->mbFastPhysicsLoad = bActive;
    }
    else if(lNum == 10)
    {
        mbDisableFlashBacks = bActive;
    }
    else if(lNum == 11)
    {
        mbDrawPhysics = bActive;
    }
    else if(lNum == 12)
    {
        mbShowErrorMessages = bActive;
    }

    else if(lNum == 13)
    {
        gpBase->mpPlayer->SetFreeCamActive(bActive);
    }
    else if(lNum == 14)
    {
        gpBase->mpPlayer->SetFreeCamSpeed( cMath::Max((float)aData.mlVal / 100.0f, 0.001f) );
    }

    else if(lNum == 17)
    {
        SetFastForward(bActive);
    }
    else if(lNum == 30)
    {
        cRenderInterpolation::SetEnabled(bActive);
        gpBase->mpConfigHandler->mbRenderInterpolation = bActive;
    }
    else if(lNum == 15)
    {
        cRendererDeferred::SetDebugRenderFrameBuffers(bActive);
    }
    else if(lNum == 31)
    {
        cRendererDeferred::SetDebugRenderLightComplexity(bActive);
    }
    else if(lNum == 32)
    {
        cRendererDeferred::SetDebugRenderOverdraw(bActive);
    }
    else if(lNum == 16)
    {
        mbPositionAttachedProps = bActive;
    }
    else if(lNum == 18)
    {
        mfPropOffsetPosX = static_cast<cWidgetTextBox *>(apWidget)->GetNumericValue();
    }
    else if(lNum == 19)
    {
        mfPropOffsetPosY = static_cast<cWidgetTextBox *>(apWidget)->GetNumericValue();
    }
    else if(lNum == 20)
    {
        mfPropOffsetPosZ = static_cast<cWidgetTextBox *>(apWidget)->GetNumericValue();
    }
    else if(lNum == 21)
    {
        mfPropOffsetRotX = static_cast<cWidgetTextBox *>(apWidget)->GetNumericValue();
    }
    else if(lNum == 22)
    {
        mfPropOffsetRotY = static_cast<cWidgetTextBox *>(apWidget)->GetNumericValue();
    }
    else if(lNum == 23)
    {
        mfPropOffsetRotZ = static_cast<cWidgetTextBox *>(apWidget)->GetNumericValue();
    }
    else if(lNum == 24)
    {
        mbShowAILog = bActive;
    }
    else if(lNum == 25)
    {
        mbShowFrameTiming = bActive;
    }


    return true;
}
kGuiCallbackDeclaredFuncEnd(cLuxDebugHandler, ChangeDebugText);

//-----------------------------------------------------------------------

bool cLuxDebugHandler::PressPrinfContDebugInfo(iWidget* apWidget, const cGuiMessageData& aData)
{
    DrawDynamicContainerDebugInfo();
    return true;
}
kGuiCallbackDeclaredFuncEnd(cLuxDebugHandler, PressPrinfContDebugInfo);

bool cLuxDebugHandler::PressRebuildDynCont(iWidget* apWidget, const cGuiMessageData& aData)
{
    Log("---------------- REBUILDING DYNAMIC --------------------\n");
    cWorld *pWorld = gpBase->mpMapHandler->GetCurrentMap()->GetWorld();
    cRenderableContainer_DynBoxTree* pBoxTree = static_cast<cRenderableContainer_DynBoxTree *>(pWorld->GetRenderableContainer(eWorldContainerType_Dynamic));
    pBoxTree->RebuildNodes();

    return true;
}
kGuiCallbackDeclaredFuncEnd(cLuxDebugHandler, PressRebuildDynCont);


//-----------------------------------------------------------------------

bool cLuxDebugHandler::PressLevelReload(iWidget* apWidget, const cGuiMessageData& aData)
{
    ReloadMap();

    return true;
}
kGuiCallbackDeclaredFuncEnd(cLuxDebugHandler, PressLevelReload);

//-----------------------------------------------------------------------

bool cLuxDebugHandler::PressQuickLevelReload(iWidget* apWidget, const cGuiMessageData& aData)
{
    QuickReloadMap();

    return true;
}
kGuiCallbackDeclaredFuncEnd(cLuxDebugHandler, PressQuickLevelReload);

//-----------------------------------------------------------------------

bool cLuxDebugHandler::PressTestChangeMapSave(iWidget* apWidget, const cGuiMessageData& aData)
{
    TestChangeMapSave();

    return true;
}
kGuiCallbackDeclaredFuncEnd(cLuxDebugHandler, PressTestChangeMapSave);

//-----------------------------------------------------------------------

bool cLuxDebugHandler::PressLoadWorld(iWidget* apWidget, const cGuiMessageData& aData)
{
    mvPickedFiles.clear();

    cGuiPopUpFilePicker* pPicker = mpGuiSet->CreatePopUpLoadFilePicker(mvPickedFiles, false, msCurrentFilePath, false, this, kGuiCallback(LoadWorldFromFilePicker));
    pPicker->AddCategory(_W("Scenes"), _W("*.map"));
    pPicker->AddFilter(0, _W("*.dae"));

    return true;
}
kGuiCallbackDeclaredFuncEnd(cLuxDebugHandler, PressLoadWorld);

bool cLuxDebugHandler::LoadWorldFromFilePicker(iWidget* apWidget, const cGuiMessageData& aData)
{
    if(mvPickedFiles.empty())
    {
        return true;
    }

    tWString& sFilePath = mvPickedFiles[0];

    msCurrentFilePath = cString::GetFilePathW(sFilePath);

    tString sMapFile = cString::To8Char(cString::GetFileNameW(sFilePath));
    gpBase->Reset();
    gpBase->StartGame(sMapFile, "", "");

    return true;
}
kGuiCallbackDeclaredFuncEnd(cLuxDebugHandler, LoadWorldFromFilePicker);

//-----------------------------------------------------------------------

bool cLuxDebugHandler::PressTelportPlayer(iWidget* apWidget, const cGuiMessageData& aData)
{
    if(mpCBPlayerStarts->GetSelectedItem() < 0)
    {
        return true;
    }

    cLuxMap *pMap = gpBase->mpMapHandler->GetCurrentMap();

    const cWidgetItem *pItem = mpCBPlayerStarts->GetItem(mpCBPlayerStarts->GetSelectedItem());
    pMap->PlacePlayerAtStartPos(cString::To8Char(pItem->GetText()));

    return true;
}
kGuiCallbackDeclaredFuncEnd(cLuxDebugHandler, PressTelportPlayer);

//-----------------------------------------------------------------------

bool cLuxDebugHandler::PressRecompileScript(iWidget* apWidget, const cGuiMessageData& aData)
{
    if(RecompileScript())
    {
        ReloadTranslations();
    }

    return true;
}
kGuiCallbackDeclaredFuncEnd(cLuxDebugHandler, PressRecompileScript);

//-----------------------------------------------------------------------

bool cLuxDebugHandler::PressReloadInsanityEffect(iWidget* apWidget, const cGuiMessageData& aData)
{
    mpCBInsanityEvents->ClearItems();
    mpCBInsanityEvents->SetSelectedItem(-1);

    gpBase->mpInsanityHandler->ReloadEvents();

    for(int i = 0; i < gpBase->mpInsanityHandler->GetEventNum(); ++i)
    {
        iLuxInsanityEvent *pEvent = gpBase->mpInsanityHandler->GetEvent(i);
        mpCBInsanityEvents->AddItem(pEvent->GetName());
    }
    if(gpBase->mpInsanityHandler->GetEventNum() > 0)
    {
        mpCBInsanityEvents->SetSelectedItem(0);
    }

    return true;
}
kGuiCallbackDeclaredFuncEnd(cLuxDebugHandler, PressReloadInsanityEffect);

//-----------------------------------------------------------------------

bool cLuxDebugHandler::PressStartInsanityEffect(iWidget* apWidget, const cGuiMessageData& aData)
{
    if(mpCBInsanityEvents->GetSelectedItem() < 0)
    {
        return true;
    }

    gpBase->mpInsanityHandler->StartEvent(mpCBInsanityEvents->GetSelectedItem());

    return true;
}
kGuiCallbackDeclaredFuncEnd(cLuxDebugHandler, PressStartInsanityEffect);

//-----------------------------------------------------------------------

bool cLuxDebugHandler::PressCloseScriptOutput(iWidget* apWidget, const cGuiMessageData& aData)
{
    mpScriptOutputWindow->SetVisible(false);
    mpScriptOutputWindow->SetEnabled(false);

    return true;
}
kGuiCallbackDeclaredFuncEnd(cLuxDebugHandler, PressCloseScriptOutput);

//-----------------------------------------------------------------------

bool cLuxDebugHandler::PressBatchLoad(iWidget* apWidget, const cGuiMessageData& aData)
{
    mvPickedFiles.clear();

    cGuiPopUpFilePicker* pPicker = mpGuiSet->CreatePopUpLoadFilePicker(mvPickedFiles, false, msCurrentFilePath, false, this, kGuiCallback(PressLoadBatchLoadFile));
    pPicker->AddCategory(_W("MapBatch"), _W("*.mapbatch"));

    return true;
}
kGuiCallbackDeclaredFuncEnd(cLuxDebugHandler, PressBatchLoad);

bool cLuxDebugHandler::PressLoadBatchLoadFile(iWidget* apWidget, const cGuiMessageData& aData)
{
    if(mvPickedFiles.empty())
    {
        return true;
    }

    LoadBatchLoadFile(mvPickedFiles[0]);

    return true;
}
kGuiCallbackDeclaredFuncEnd(cLuxDebugHandler, PressLoadBatchLoadFile);


//-----------------------------------------------------------------------