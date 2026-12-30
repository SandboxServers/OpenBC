# Counts which of the engine's text getters hand back None (each costs one reference), and who asked.
# Run once in a client after joining: import or exec, then CountNones.Start(); CountNones.Report() returns lines.
import App, Appc, sys, new      # the game's Python has no types module

NAMES = ['TGConfigMapping_GetStringValue', 'TGObject_GetIndentString', 'TGBufferStream_GetBuffer', 'TGLocalizationDatabase_GetFilename', 'TGIcon_GetIconGroupName', 'TGIconGroup_GetName', 'TGFontGroup_GetFontName', 'TGUITheme_GetWindowFrameName', 'TGUITheme_GetButtonFrameName', 'TGUITheme_GetDialogFrameName', 'TGUITheme_GetThemeName', 'TGConsole_GetPyString', 'TGPrompt_GetCString', 'TGSound_GetGroup', 'TGSound_GetSoundName', 'TGSound_GetFileName', 'TGModelPropertyInstance_GetHardpointName', 'TGMessage_GetData', 'TGNetwork_GetCName', 'TGNetwork_GetLocalIPAddress', 'TGWinsockNetwork_GetLocalIPAddress', 'TGNetGroup_GetName', 'UtopiaModule_GetSaveFilename', 'UtopiaModule_GetLoadFilename', 'UtopiaModule_GetGameVersion', 'UtopiaModule_GetGameName', 'UtopiaModule_GetGamePath', 'UtopiaModule_GetDataPath', 'UtopiaApp_GetDeviceDesc', 'SetClass_GetRegionModule', 'SetClass_GetName', 'ScriptObject_GetScript', 'Game_GetLastSavedGame', 'Game_GetPlayerHardpointFileName', 'BaseObjectClass_GetName', 'CameraMode_GetName', 'Backdrop_GetModelName', 'SetFloatVarEvent_GetScope', 'SetFloatVarEvent_GetName', 'VarManagerClass_GetStringVariable', 'ImageManagerClass_FindDetailPath', 'TGStringToStringMap_GetDest', 'GraphicsModeInfo_GetDevice', 'GraphicsModeInfo_GetLcarsString', 'GraphicsModeInfo_GetLcarsModule', 'CharacterAction_GetDetail', 'CharacterClass_GetYesSir', 'CharacterClass_GetLocation', 'CharacterClass_GetTurnTowardsLocation', 'CharacterClass_GetCharacterName', 'CharacterClass_GetPositionLookAtName', 'BridgeSet_GetConfig', 'BridgeObjectClass_CreateEffect', 'ArtificialIntelligence_GetName', 'ShipClass_GetScript', 'ShipClass_GetDeathScript', 'ShipSubsystem_GetName', 'FiringChain_GetName', 'WeaponSystem_GetFiringChainName', 'Torpedo_GetModuleName', 'Torpedo_GetLaunchSound', 'EnergyWeapon_GetFireSound', 'EnergyWeapon_GetFireStartSound', 'EnergyWeapon_GetFireLoopSound', 'WarpEvent_GetDestinationSetName', 'WarpEvent_GetPlacementName', 'BridgeEffectAction_GetHardpointName', 'WarpSequence_GetDestination', 'WarpSequence_GetPlacementName', 'WarpSequence_GetDestinationMission', 'WarpSequence_GetDestinationEpisode', 'STFileMenu_GetDir', 'STFileMenu_GetFilter', 'STWarpButton_GetDestination', 'SortedRegionMenu_GetRegionName', 'SortedRegionMenu_GetEpisodeName', 'SortedRegionMenu_GetMissionName', 'SortedRegionMenu_GetPlacementName', 'PlacementObject_GetModelName', 'EnergyWeaponProperty_GetFireSound', 'PhaserProperty_GetTextureName', 'PulseWeaponProperty_GetModuleName', 'TractorBeamProperty_GetTextureName', 'TorpedoAmmoType_GetLaunchSound', 'TorpedoAmmoType_GetAmmoName', 'TorpedoAmmoType_GetTorpedoScript', 'TorpedoAmmoType_m_pcModule_get', 'TorpedoAmmoType_m_pcLaunchSound_get', 'TorpedoSystemProperty_GetTorpedoScript', 'ShipProperty_GetShipName', 'ShipProperty_GetModelFilename', 'ShipProperty_GetAIString', 'ShipProperty_GetDeathExplosionSound', 'ImpulseEngineProperty_GetEngineSound', 'BlinkingLightProperty_GetTextureName', 'ServerListEvent_GetServerName', 'ServerListEvent_GetMissionName', 'ServerListEvent_GetAddress', 'ServerListEvent_GetVersion', 'SortServerListEvent_GetSortBy']

g_dCounts = {}

class Counted:
    def __init__(self, sName, fOld):
        self.sName = sName
        self.fOld = fOld
    def __call__(self, *args):
        r = apply(self.fOld, args)
        if r is None:
            try:
                raise "here"
            except:
                pFrame = sys.exc_info()[2].tb_frame.f_back
            sys.exc_traceback = None
            if pFrame is None:
                sKey = self.sName + " <engine>"
            else:
                pCode = pFrame.f_code
                sKey = self.sName + " " + pCode.co_filename + ":" + pCode.co_name + ":" + str(pFrame.f_lineno)
            g_dCounts[sKey] = g_dCounts.get(sKey, 0) + 1
        return r

def Start():
    dOld = {}
    for sName in NAMES:
        if Appc.__dict__.has_key(sName):
            fOld = Appc.__dict__[sName]
            dOld[id(fOld)] = Counted(sName, fOld)
            Appc.__dict__[sName] = dOld[id(fOld)]
    iMethods = 0
    tClass = type(App.NiPoint2)
    tMethod = type(App.NiPoint2.Length)
    for pClass in App.__dict__.values():
        if type(pClass) == tClass:
            for sAttr, pValue in pClass.__dict__.items():
                if type(pValue) == tMethod and dOld.has_key(id(pValue.im_func)):
                    setattr(pClass, sAttr, new.instancemethod(dOld[id(pValue.im_func)], None, pClass))
                    iMethods = iMethods + 1
    return len(dOld), iMethods

def Report():
    lItems = []
    for sKey, iCount in g_dCounts.items():
        lItems.append((iCount, sKey))
    lItems.sort()
    lItems.reverse()
    return lItems
