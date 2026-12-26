// Description binaire des objets Unity lus dans l'APK, réduite aux champs dont le moteur se sert (les autres sont
// sautés). Grammaire : « nom:type », champs séparés par des espaces ;
//   b B h H i I q Q f d  entiers et réels (8 à 64 bits, signés ou non), ? booléen, s texte, D octets (taille puis
//   données), P référence vers un autre objet, {...} structure, [...] tableau (nombre, puis éléments),
//   _n saut de n octets, ~ alignement sur 4 octets. Un champ sans nom est lu puis oublié.
#pragma once

namespace reigns {

struct Layout { const char* name; const char* text; };

static const Layout kLayouts[] = {
    {"AchieveBox",
     "m_GameObject:P ~ m_Enabled:B ~ _12 ~ m_Name:s ~ titleTxt:P descriptTxt:P sfx:i"},
    {"AnimationClip",
     "m_Name:s ~ _3 ~ m_RotationCurves:[:{curve:{m_Curve:[:{time:f _84}] ~ _12} path:s ~}] ~ "
     "m_CompressedRotationCurves:[:{m_Path:s ~ m_Times:{m_NumItems:I m_Data:D ~ m_BitSize:B ~} "
     "m_Values:{m_NumItems:I m_Data:D ~} m_Slopes:{m_NumItems:I m_Range:f m_Start:f m_Data:D ~ m_BitSize:B ~} "
     "m_PreInfinity:i m_PostInfinity:i}] ~ m_EulerCurves:[:{curve:{m_Curve:[:{time:f _64}] ~ _12} path:s ~}] ~ "
     "m_PositionCurves:[:{curve:{m_Curve:[:{time:f _64}] ~ _12} path:s ~}] ~ "
     "m_ScaleCurves:[:{curve:{m_Curve:[:{time:f _64}] ~ _12} path:s ~}] ~ "
     "m_FloatCurves:[:{curve:{m_Curve:[:{time:f _24}] ~ _12} attribute:s ~ path:s ~ _20}] ~ "
     "m_PPtrCurves:[:{curve:[:{time:f _12}] ~ attribute:s ~ path:s ~ _20}] ~ m_SampleRate:f _32 "
     "m_MuscleClip:{m_DeltaPose:{_68 m_GoalArray:[:{m_X:{t:{x:f y:f z:f} q:{x:f y:f z:f w:f} s:{x:f y:f z:f}} "
     "m_WeightT:f m_WeightR:f m_HintT:{x:f y:f z:f} m_HintWeightT:f}] _40 :[:f] _56 :[:f] _16 :[:f] "
     "m_TDoFArray:[:{x:f y:f z:f}]} _172 m_Clip:{data:{m_StreamedClip:{data:[:I] curveCount:H _2} "
     "m_DenseClip:{m_FrameCount:i m_CurveCount:I m_SampleRate:f m_BeginTime:f m_SampleArray:[:f]} "
     "m_ConstantClip:{data:[:f]}}} m_StartTime:f m_StopTime:f _16 :[:i] m_ValueArrayDelta:[:{m_Start:f "
     "m_Stop:f}] :[:f] _1 m_LoopTime:? _9 ~} m_ClipBindingConstant:{genericBindings:[:{path:I attribute:I _12 "
     "typeID:i customType:B isPPtrCurve:B _2 ~}] ~ :[:P] ~} _2 ~ m_Events:[:{time:f functionName:s ~ data:s ~ "
     "_24}]"},
    {"Animator",
     "m_GameObject:P m_Enabled:B ~ _12 m_Controller:P"},
    {"AnimatorController",
     "m_Name:s ~ _4 m_Controller:{:[_20 :[_8] _14 ~] "
     "m_StateMachineArray:[:{data:{m_StateConstantArray:[:{data:{m_TransitionConstantArray:[:{data:{m_ConditionConstantArray:[:{data:{_4 "
     "m_EventID:I _4 m_ExitTime:f}}] m_DestinationState:I _12 m_TransitionDuration:f _4 m_ExitTime:f "
     "m_HasExitTime:? _1 ~ _6 ~}}] :[_4] m_BlendTreeConstantArray:[:{data:{m_NodeArray:[:{data:{_12 :[_4] "
     ":[_4] :[_8] :[_4] :[_8] :[_4] :[:[_4]] :[_4] _1 ~ m_ClipID:I _9 ~}}]}}] m_NameID:I _28 m_Speed:f _6 "
     "m_Loop:? _1 ~}}] m_AnyStateTransitionConstantArray:[:{data:{m_ConditionConstantArray:[:{data:{_4 "
     "m_EventID:I _4 m_ExitTime:f}}] m_DestinationState:I _12 m_TransitionDuration:f _4 m_ExitTime:f "
     "m_HasExitTime:? _1 ~ _6 ~}}] m_SelectorStateConstantArray:[:{data:{m_TransitionConstantArray:[:{data:{_4 "
     "m_ConditionConstantArray:[:{data:{_4 m_EventID:I _4 m_ExitTime:f}}]}}] _5 ~}}] m_DefaultState:I _4}}] "
     ":[_12] :[_12] :[_16] :[_12] :[_4] :[_4] :[_1] ~} m_TOS:[:{first:I second:s ~}] m_AnimationClips:[:P]"},
    {"AudioClip",
     "m_Name:s ~ _4 m_Channels:i m_Frequency:i _10 ~ _7 ~ m_Resource:{m_Source:s ~ m_Offset:Q m_Size:Q}"},
    {"AudioMixerController",
     ":s ~ _24 :[_12] ~ _17 ~ _4 ~ m_MixerConstant:{groups:[:{parentConstantIndex:i volumeIndex:I _7 ~}] "
     ":[_16] effects:[:{type:i groupConstantIndex:I _13 ~ parameterIndices:[:I]}] :[_16] _4 snapshots:[:{_4 "
     "values:[:f] :[_4] :[_4]}] :[_16] groupNameBuffer:[:B] ~ snapshotNameBuffer:[:B] ~ :[_1] ~ "
     "exposedParameterNames:[:I] exposedParameterIndices:[:I]}"},
    {"AudioMixerGroupController",
     "m_Name:s"},
    {"AudioSource",
     "m_GameObject:P m_Enabled:B ~ OutputAudioMixerGroup:P _25 ~ m_Volume:f m_Pitch:f Loop:? _3 ~ _16 Pan2D:f"},
    {"AutoSelectMe",
     "m_GameObject:P ~ m_Enabled:B ~ _12 ~ m_Name:s"},
    {"AutoText",
     "m_GameObject:P ~ m_Enabled:B ~ _12 ~ m_Name:s ~ DefaultTransfo:{x:f y:f} ~ retrieveText:? ~ _4 "
     "moveAndBack:{x:f y:f} ~ _4 speed:f _4 txtId:i"},
    {"BackgroundAct",
     "m_GameObject:P ~ m_Enabled:B ~ _12 ~ m_Name:s ~ _12 question:P who:P mainColor:{r:f g:f b:f a:f} ~ "
     "secondColor:{r:f g:f b:f a:f} ~ backs:[:P] backUI:P backBottom:P backTop:P backDuel:P"},
    {"BearersStats",
     "m_GameObject:P ~ m_Enabled:B ~ _12 ~ m_Name:s ~ portraitPrefab:P"},
    {"Button",
     "m_GameObject:P ~ m_Enabled:B ~ _12 ~ m_Name:s ~ m_Navigation:{m_Mode:i _1 ~ m_SelectOnUp:P "
     "m_SelectOnDown:P m_SelectOnLeft:P m_SelectOnRight:P} ~ m_Transition:i m_Colors:{m_NormalColor:{r:f g:f "
     "b:f a:f} ~ m_HighlightedColor:{r:f g:f b:f a:f} ~ m_PressedColor:{r:f g:f b:f a:f} ~ "
     "m_SelectedColor:{r:f g:f b:f a:f} ~ m_DisabledColor:{r:f g:f b:f a:f} ~ m_ColorMultiplier:f "
     "m_FadeDuration:f} ~ _48 ~ :s ~ :s ~ :s ~ :s ~ :s ~ m_Interactable:? ~ m_TargetGraphic:P "
     "m_OnClick:{m_PersistentCalls:{m_Calls:[:{m_Target:P :s ~ m_MethodName:s ~ m_Mode:i _12 :s ~ _8 :s ~ _1 ~ "
     "_4}]}}"},
    {"Camera",
     "m_GameObject:P m_Enabled:B"},
    {"Canvas",
     "m_GameObject:P m_Enabled:B ~ _16 m_PlaneDistance:f"},
    {"CanvasScaler",
     "m_GameObject:P ~ m_Enabled:B ~ _12 ~ m_Name:s ~ _12 m_ReferenceResolution:{x:f y:f} ~ _4 "
     "m_MatchWidthOrHeight:f"},
    {"CharacterCard",
     "m_GameObject:P ~ m_Enabled:B ~ _12 ~ m_Name:s ~ mytrans:P anima:P sprite:P fond:P yesSign:P noSign:P "
     "fondyesno:P _4 voType:i voPitch:f voCenterFrequ:f voFrequGain:f voOverlap:f voVolume:f voForceVO:? ~ "
     "hasEyes:? ~ keepEyes:? ~ blink:P eyes:P eyesUpMove:f eyesLatMove:f"},
    {"ChronoAct",
     "m_GameObject:P ~ m_Enabled:B ~ _12 ~ m_Name:s ~ optionKingdom:P :[_12] restartTxt:P newkingTxt:P "
     "reignPrefab:P main:P yearSign:P year:P _12 :[_12] _36 fondInter:P deadKingGroup:P gameOver:P"},
    {"ChronoReign",
     "m_GameObject:P ~ m_Enabled:B ~ _12 ~ m_Name:s ~ unactiveCol:{r:f g:f b:f a:f} ~ activeCol:{r:f g:f b:f "
     "a:f} ~ deathmask:P texts:P kingname:P description:P hiddenDeath:{r:f g:f b:f a:f}"},
    {"DataAnim",
     "m_GameObject:P ~ m_Enabled:B ~ _12 ~ m_Name:s ~ mask:P skull:P gauge:P arrow:P _24 unknownArrow:P _13 ~ "
     "add:P dangerCol:{r:f g:f b:f a:f} ~ lockCol:{r:f g:f b:f a:f} ~ normCol:{r:f g:f b:f a:f} ~ "
     "normMaskCol:{r:f g:f b:f a:f} ~ amount:P lockIcon:P moveIcon:P"},
    {"DeadKingAct",
     "m_GameObject:P ~ m_Enabled:B ~ _12 ~ m_Name:s ~ highscoreTxt:P yearsTxt:P _60 isdead:P"},
    {"DeathsStats",
     "m_GameObject:P ~ m_Enabled:B ~ _12 ~ m_Name:s ~ portraitPrefab:P"},
    {"DialogAct",
     "m_GameObject:P ~ m_Enabled:B ~ _12 ~ m_Name:s ~ actionTxt:P _12 cancelTxt:P labelTxt:P"},
    {"Dropdown",
     "m_GameObject:P ~ m_Enabled:B ~ _12 ~ m_Name:s ~ m_Navigation:{m_Mode:i _1 ~ m_SelectOnUp:P "
     "m_SelectOnDown:P m_SelectOnLeft:P m_SelectOnRight:P} ~ m_Transition:i m_Colors:{m_NormalColor:{r:f g:f "
     "b:f a:f} ~ m_HighlightedColor:{r:f g:f b:f a:f} ~ m_PressedColor:{r:f g:f b:f a:f} ~ "
     "m_SelectedColor:{r:f g:f b:f a:f} ~ m_DisabledColor:{r:f g:f b:f a:f} ~ m_ColorMultiplier:f "
     "m_FadeDuration:f} ~ _48 ~ :s ~ :s ~ :s ~ :s ~ :s ~ m_Interactable:? ~ m_TargetGraphic:P _12 "
     "m_CaptionText:P"},
    {"DuelAct",
     "m_GameObject:P ~ m_Enabled:B ~ _12 ~ m_Name:s ~ _36 :[_12] king:P kingGhost:P oppo:P topUi:P "
     "referenceFight:[:{chain:i category:i moves:[:i]}] bearersMoves:[:{bearer:i chains:[:i]}]"},
    {"DungeonAct",
     "m_GameObject:P ~ m_Enabled:B ~ _12 ~ m_Name:s"},
    {"EffectBox",
     "m_GameObject:P ~ m_Enabled:B ~ _12 ~ m_Name:s ~ icon:P title:P description:P"},
    {"EffectCard",
     "m_GameObject:P ~ m_Enabled:B ~ _12 ~ m_Name:s ~ mytrans:P anima:P sprite:P fond:P yesSign:P noSign:P "
     "fondyesno:P _4 icon:P title:P description:P _12 question:P"},
    {"EffectsStats",
     "m_GameObject:P ~ m_Enabled:B ~ _12 ~ m_Name:s ~ _12 noeffect:P _12 content:P effectBoxPrefab:P"},
    {"EndCard",
     "m_GameObject:P ~ m_Enabled:B ~ _12 ~ m_Name:s ~ mytrans:P anima:P sprite:P fond:P yesSign:P noSign:P "
     "fondyesno:P"},
    {"EventTrigger",
     "m_GameObject:P ~ m_Enabled:B ~ _12 ~ m_Name:s ~ m_Delegates:[:{eventID:i "
     "callback:{m_PersistentCalls:{m_Calls:[:{m_Target:P :s ~ m_MethodName:s ~ m_Mode:i _12 :s ~ _8 :s ~ _1 ~ "
     "_4}]}}}]"},
    {"FighterAct",
     "m_GameObject:P ~ m_Enabled:B ~ _12 ~ m_Name:s ~ _1 ~ knifeprefab:P pencilprefab:P _4 image:P"},
    {"Font",
     "m_Name:s ~ m_LineSpacing:f _12 m_FontSize:f _12 ~ _20 :[_41 ~] ~ :[_8] _4 ~ m_FontData:D ~ m_Ascent:f _8 "
     ":[:s ~] ~ m_FallbackFonts:[:P]"},
    {"GameAct",
     "m_GameObject:P ~ m_Enabled:B ~ _12 ~ m_Name:s ~ :s ~ :s ~ _4 defaultBearers:[:i] family:[:i] pets:[:i] "
     "susceptible:[:i] _12 startage:i _24 modalPrefab:P gameUI:P modalUI:P interUI:P characterRepo:P "
     "question:P :s ~ yearSign:P inpower:P kingSign:P ageSign:P character:P :[:s ~] :[:s ~] :s ~ :s ~ :s ~ "
     "uielements:[:{var:i datanim:P}] :[:s ~ _4 :s ~ :s ~ :s ~ :s ~ :s ~ _4 :s ~ :[_4 :s ~ _13 ~] _13 ~ _1 ~ "
     ":[_4 :s ~ _5 ~ _8] :[_4 :s ~ _5 ~ _8]] :[:s ~ _4 :s ~ :s ~ :s ~ :s ~ :s ~ _4 :s ~ :[_4 :s ~ _13 ~] _13 ~ "
     "_1 ~ :[_4 :s ~ _5 ~ _8] :[_4 :s ~ _5 ~ _8]] :[_4 :s ~ _4] :s ~ _4 :s ~ :s ~ :s ~ :s ~ :s ~ _4 :s ~ :[_4 "
     ":s ~ _13 ~] _13 ~ _1 ~ :[_4 :s ~ _5 ~ _8] :[_4 :s ~ _5 ~ _8] _12 intercaleSc:P objectiveSc:P effectSc:P "
     "endSc:P bearers:[:{name:s ~ :s ~ _1 ~ bearer:i _1 ~ _4}] dataCustom:[:{var:s ~ _4}] dataVar:[:{var:i "
     "_4}] :[:s ~] seenBearers:[:i] seenEnds:[data:s ~] _12 lastage:i _25 ~ _1 ~ _84 turns:i _1 ~ _12 "
     "optionKingdom:P"},
    {"GameObject",
     "m_Component:[:{component:P}] ~ m_Layer:I m_Name:s ~ _2 m_IsActive:?"},
    {"HomonculusAct",
     "m_GameObject:P ~ m_Enabled:B ~ _12 ~ m_Name:s"},
    {"Image",
     "m_GameObject:P ~ m_Enabled:B ~ _12 ~ m_Name:s ~ _12 m_Color:{r:f g:f b:f a:f} ~ m_RaycastTarget:? ~ _16 "
     "~ _1 ~ :[_12 :s ~ :s ~ _16 :s ~ _8 :s ~ _1 ~ _4] m_Sprite:P m_Type:i m_PreserveAspect:? ~ m_FillCenter:? "
     "~ m_FillMethod:i m_FillAmount:f m_FillClockwise:? ~ m_FillOrigin:i"},
    {"IntercaleCard",
     "m_GameObject:P ~ m_Enabled:B ~ _12 ~ m_Name:s ~ mytrans:P anima:P sprite:P fond:P yesSign:P noSign:P "
     "fondyesno:P _4 intercaleTxt:P"},
    {"JukeBox",
     "m_GameObject:P ~ m_Enabled:B ~ _12 ~ m_Name:s ~ _4 voces:[:{type:i dataRef:{var:i _4} speakers:[:P] "
     "clips:[:P] _12}] _8 MasterMix:P _12 musics:[:{name:s ~ SSamples:[:P] SFallback:s ~ ASamples:[:P] "
     "AFallback:s ~ TSamples:[:P] TFallback:s ~ BSamples:[:P] BFallback:s ~ conditions:[:{_4 :s ~ _4 value:f "
     "bearer:i _1 ~}] _5 ~ _17 ~}] _20 allvo:[:{type:i samples:[data:s ~]}] sfxSources:[:P] uiSources:[:P] "
     "ambientSources:[:P] songSources:[:P] voSources:[:P] samples:[:{type:i source:i clips:[:P] _24 loop:? ~}]"},
    {"KingdomAct",
     "m_GameObject:P ~ m_Enabled:B ~ _12 ~ m_Name:s ~ _12 :[:s ~ :s ~ :s ~ :s ~ _1 ~ _8] kingdomBloc:P "
     "effectsBloc:P objectivesBloc:P optionsBloc:P bearersBloc:P deathsBloc:P _12 achieveTxts:[:P] :[_12] "
     "scoreKingTxts:[:P] scoreYearsTxts:[:P]"},
    {"LanguageOption",
     "m_GameObject:P ~ m_Enabled:B ~ _12 ~ m_Name:s ~ applyBut:P dropLang:P"},
    {"Leadbut",
     "m_GameObject:P ~ m_Enabled:B ~ _12 ~ m_Name:s"},
    {"Mask",
     "m_GameObject:P ~ m_Enabled:B ~ _12 ~ m_Name:s ~ m_ShowMaskGraphic:?"},
    {"Mesh",
     "m_Name:s ~ m_SubMeshes:[:{firstByte:I indexCount:I topology:i baseVertex:I _32}] ~ :[_40] ~ :[_10 ~] ~ "
     ":[:s ~ _12] ~ :[_4] ~ :[_64] ~ :[_4] ~ _4 :[_24] ~ m_VariableBoneCountWeights:{m_Data:[:I] ~} "
     "m_MeshCompression:B _3 ~ m_IndexFormat:i m_IndexBuffer:D ~ m_VertexData:{m_VertexCount:I "
     "m_Channels:[:{stream:B offset:B format:B dimension:B}] ~ m_DataSize:D ~} ~ "
     "m_CompressedMesh:{m_Vertices:{m_NumItems:I m_Range:f m_Start:f m_Data:D ~ m_BitSize:B ~} "
     "m_UV:{m_NumItems:I m_Range:f m_Start:f m_Data:D ~ m_BitSize:B ~} m_Normals:{m_NumItems:I m_Range:f "
     "m_Start:f m_Data:D ~ m_BitSize:B ~} m_Tangents:{m_NumItems:I m_Range:f m_Start:f m_Data:D ~ m_BitSize:B "
     "~} m_Weights:{m_NumItems:I m_Data:D ~ m_BitSize:B ~} m_NormalSigns:{m_NumItems:I m_Data:D ~ m_BitSize:B "
     "~} m_TangentSigns:{m_NumItems:I m_Data:D ~ m_BitSize:B ~} m_FloatColors:{m_NumItems:I m_Range:f "
     "m_Start:f m_Data:D ~ m_BitSize:B ~} m_BoneIndices:{m_NumItems:I m_Data:D ~ m_BitSize:B ~} "
     "m_Triangles:{m_NumItems:I m_Data:D ~ m_BitSize:B ~} _4}"},
    {"ModalAct",
     "m_GameObject:P ~ m_Enabled:B ~ _12 ~ m_Name:s ~ _12 objectivePrefab:P effectPrefab:P achievementPrefab:P "
     "highscorePrefab:P contentBox:P but:P"},
    {"MonoBehaviour",
     "m_GameObject:P m_Enabled:B ~ m_Script:P m_Name:s"},
    {"MonoScript",
     ":s ~ _20 m_ClassName:s"},
    {"NewsetBox",
     "m_GameObject:P ~ m_Enabled:B ~ _12 ~ m_Name:s ~ setTxt:P"},
    {"ObjectiveAct",
     "m_GameObject:P ~ m_Enabled:B ~ _12 ~ m_Name:s ~ :[:s ~ _8 :s ~ :s ~ :s ~ :[_4 :s ~ _13 ~] _4] :[:s ~ _8 "
     ":s ~ :s ~ :s ~ :[_4 :s ~ _13 ~] _4] _12 newcardsPrefab:P"},
    {"ObjectiveBox",
     "m_GameObject:P ~ m_Enabled:B ~ _12 ~ m_Name:s ~ validCol:{r:f g:f b:f a:f} ~ starPrefab:P activeCol:{r:f "
     "g:f b:f a:f} ~ hiddenCol:{r:f g:f b:f a:f} ~ checkbox:P text:P :s ~ _8 :s ~ :s ~ :s ~ :[_4 :s ~ _13 ~] "
     "_4 nick:P"},
    {"ObjectiveCard",
     "m_GameObject:P ~ m_Enabled:B ~ _12 ~ m_Name:s ~ mytrans:P anima:P sprite:P fond:P yesSign:P noSign:P "
     "fondyesno:P"},
    {"ObjectivesStats",
     "m_GameObject:P ~ m_Enabled:B ~ _12 ~ m_Name:s ~ objectivePrefab:P"},
    {"OpenLink",
     "m_GameObject:P ~ m_Enabled:B ~ _12 ~ m_Name:s"},
    {"RawImage",
     "m_GameObject:P ~ m_Enabled:B ~ _12 ~ m_Name:s ~ _12 m_Color:{r:f g:f b:f a:f} ~ m_RaycastTarget:? ~ _16 "
     "~ _1 ~ :[_12 :s ~ :s ~ _16 :s ~ _8 :s ~ _1 ~ _4] m_Texture:P m_UVRect:{m_XMin:f m_YMin:f m_Width:f "
     "m_Height:f}"},
    {"RectMask2D",
     "m_GameObject:P ~ m_Enabled:B ~ _12 ~ m_Name:s ~ m_Padding:{x:f y:f z:f w:f}"},
    {"RectTransform",
     "m_GameObject:P m_LocalRotation:{x:f y:f z:f w:f} m_LocalPosition:{x:f y:f z:f} m_LocalScale:{x:f y:f "
     "z:f} ~ m_Children:[:P] ~ m_Father:P m_AnchorMin:{x:f y:f} m_AnchorMax:{x:f y:f} m_AnchoredPosition:{x:f "
     "y:f} m_SizeDelta:{x:f y:f} m_Pivot:{x:f y:f}"},
    {"RedDwarfAct",
     "m_GameObject:P ~ m_Enabled:B ~ _12 ~ m_Name:s ~ wonCol:{r:f g:f b:f a:f} ~ lossColor:{r:f g:f b:f a:f} ~ "
     "_48 dice:[:P] _12 dice1:P dice2:P"},
    {"ResolutionOption",
     "m_GameObject:P ~ m_Enabled:B ~ _12 ~ m_Name:s ~ applyBut:P"},
    {"ResourceManager",
     "m_Container:[:{first:s ~ second:P}]"},
    {"SVGAsset",
     "_12 ~ _1 ~ _12 ~ m_Name:s ~ _20 _sharedMesh:P _1 ~ _1 ~ _1 ~ _1 ~ :[:[_8 ~] _16 ~] _13 ~ _1 ~ _1 ~ _13 ~ "
     "_pivotPoint:{x:f y:f}"},
    {"SVGFrameAnimator",
     "m_GameObject:P ~ m_Enabled:B ~ _12 ~ m_Name:s ~ frames:[:P] frameIndex:f"},
    {"SVGImage",
     "m_GameObject:P ~ m_Enabled:B ~ _12 ~ m_Name:s ~ _12 m_Color:{r:f g:f b:f a:f} ~ m_RaycastTarget:? ~ _16 "
     "~ _1 ~ :[_12 :s ~ :s ~ _16 :s ~ _8 :s ~ _1 ~ _4] _vectorGraphics:P m_Type:i m_PreserveAspect:? ~ "
     "m_UsePivot:?"},
    {"ScrollRect",
     "m_GameObject:P ~ m_Enabled:B ~ _12 ~ m_Name:s ~ m_Content:P _1 ~ m_Vertical:? ~ m_MovementType:i "
     "m_Elasticity:f m_Inertia:? ~ m_DecelerationRate:f _4 m_Viewport:P _12 m_VerticalScrollbar:P _16 "
     "m_OnValueChanged:{m_PersistentCalls:{m_Calls:[:{m_Target:P :s ~ m_MethodName:s ~ m_Mode:i _12 :s ~ _8 :s "
     "~ _1 ~ _4}]}}"},
    {"Scrollbar",
     "m_GameObject:P ~ m_Enabled:B ~ _12 ~ m_Name:s ~ m_Navigation:{m_Mode:i _1 ~ m_SelectOnUp:P "
     "m_SelectOnDown:P m_SelectOnLeft:P m_SelectOnRight:P} ~ m_Transition:i m_Colors:{m_NormalColor:{r:f g:f "
     "b:f a:f} ~ m_HighlightedColor:{r:f g:f b:f a:f} ~ m_PressedColor:{r:f g:f b:f a:f} ~ "
     "m_SelectedColor:{r:f g:f b:f a:f} ~ m_DisabledColor:{r:f g:f b:f a:f} ~ m_ColorMultiplier:f "
     "m_FadeDuration:f} ~ _48 ~ :s ~ :s ~ :s ~ :s ~ :s ~ m_Interactable:? ~ m_TargetGraphic:P m_HandleRect:P "
     "m_Direction:i _8 m_NumberOfSteps:i m_OnValueChanged:{m_PersistentCalls:{m_Calls:[:{m_Target:P :s ~ "
     "m_MethodName:s ~ m_Mode:i _12 :s ~ _8 :s ~ _1 ~ _4}]}}"},
    {"SingingAct",
     "m_GameObject:P ~ m_Enabled:B ~ _12 ~ m_Name:s"},
    {"Slider",
     "m_GameObject:P ~ m_Enabled:B ~ _12 ~ m_Name:s ~ m_Navigation:{m_Mode:i _1 ~ m_SelectOnUp:P "
     "m_SelectOnDown:P m_SelectOnLeft:P m_SelectOnRight:P} ~ m_Transition:i m_Colors:{m_NormalColor:{r:f g:f "
     "b:f a:f} ~ m_HighlightedColor:{r:f g:f b:f a:f} ~ m_PressedColor:{r:f g:f b:f a:f} ~ "
     "m_SelectedColor:{r:f g:f b:f a:f} ~ m_DisabledColor:{r:f g:f b:f a:f} ~ m_ColorMultiplier:f "
     "m_FadeDuration:f} ~ _48 ~ :s ~ :s ~ :s ~ :s ~ :s ~ m_Interactable:? ~ m_TargetGraphic:P m_FillRect:P "
     "m_HandleRect:P m_Direction:i _9 ~ _4 m_OnValueChanged:{m_PersistentCalls:{m_Calls:[:{m_Target:P :s ~ "
     "m_MethodName:s ~ m_Mode:i _12 :s ~ _8 :s ~ _1 ~ _4}]}}"},
    {"Sprite",
     "m_Name:s ~ m_Rect:{x:f y:f width:f height:f} _8 m_Border:{x:f y:f z:f w:f} m_PixelsToUnits:f "
     "m_Pivot:{x:f y:f} _5 ~ _24 :[:s ~] ~ _12 ~ m_RD:{texture:P _12 secondaryTextures:[:{texture:P :s ~}] ~ "
     ":[_48] ~ :[_1] ~ _4 :[_4] ~ :D ~ :[_64] ~ textureRect:{x:f y:f width:f height:f} _40}"},
    {"SpriteRenderer",
     "m_GameObject:P m_Enabled:?"},
    {"Text",
     "m_GameObject:P ~ m_Enabled:B ~ _12 ~ m_Name:s ~ _12 m_Color:{r:f g:f b:f a:f} ~ m_RaycastTarget:? ~ _16 "
     "~ _1 ~ :[_12 :s ~ :s ~ _16 :s ~ _8 :s ~ _1 ~ _4] m_FontData:{m_Font:P m_FontSize:i m_FontStyle:i "
     "m_BestFit:? ~ m_MinSize:i m_MaxSize:i m_Alignment:i _1 ~ m_RichText:? ~ m_HorizontalOverflow:i "
     "m_VerticalOverflow:i m_LineSpacing:f} m_Text:s"},
    {"TextAsset",
     "m_Name:s ~ m_Script:s"},
    {"Texture2D",
     "m_Name:s ~ _1 ~ m_Width:i m_Height:i _8 m_TextureFormat:i _7 ~ :s ~ _1 ~ _4 ~ _40 :[_1] ~ image data:D ~ "
     "m_StreamData:{offset:Q size:I path:s ~}"},
    {"Toggle",
     "m_GameObject:P ~ m_Enabled:B ~ _12 ~ m_Name:s ~ m_Navigation:{m_Mode:i _1 ~ m_SelectOnUp:P "
     "m_SelectOnDown:P m_SelectOnLeft:P m_SelectOnRight:P} ~ m_Transition:i m_Colors:{m_NormalColor:{r:f g:f "
     "b:f a:f} ~ m_HighlightedColor:{r:f g:f b:f a:f} ~ m_PressedColor:{r:f g:f b:f a:f} ~ "
     "m_SelectedColor:{r:f g:f b:f a:f} ~ m_DisabledColor:{r:f g:f b:f a:f} ~ m_ColorMultiplier:f "
     "m_FadeDuration:f} ~ _48 ~ :s ~ :s ~ :s ~ :s ~ :s ~ m_Interactable:? ~ m_TargetGraphic:P _4 graphic:P _12 "
     "onValueChanged:{m_PersistentCalls:{m_Calls:[:{m_Target:P :s ~ m_MethodName:s ~ m_Mode:i _12 :s ~ _8 :s ~ "
     "_1 ~ _4}]}}"},
    {"Transform",
     "m_GameObject:P m_LocalRotation:{x:f y:f z:f w:f} m_LocalPosition:{x:f y:f z:f} m_LocalScale:{x:f y:f "
     "z:f} ~ m_Children:[:P] ~ m_Father:P"},
    {"VideoPlayer",
     "m_GameObject:P m_Enabled:B"},
};

}  // namespace reigns
