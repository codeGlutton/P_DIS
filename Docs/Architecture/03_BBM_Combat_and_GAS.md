# 03. BBM 전투 시뮬레이션 · GAS · 전투원 (`Source/BBM/Combat/`)

1D 라인 전투 시뮬레이션, 전투원 폰·애니메이션, GAS 어트리뷰트 및 팀 태도 기능의 아키텍처 명세임.

## 1. 1D 전투 시뮬레이션 및 타일 맵 (`Source/BBM/Combat/`)
- **전투 매니저/시뮬레이터**: `UBBMCombatManagerSubsystem` (순수 1D 전투 엔진 — `ResetCombatState`, `SetEncounterContext` 기반 `BattleTileMapActor`·`EncounterSubsystemRef` 참조·요청 연동 및 레인 소유권 `ABBM1DTileMapActor` 이관, `UBBMGlobalSettings::GetMaxBeatsPerTurn()` 기반 통합 시뮬레이션 `ExecuteTurnSimulation` ← `SimulateTurn`/`ExecuteRerollTurn` 리롤 1턴 휴식, `ProcessBattleOutcome(true)` 시 잔여 `UsedItemStorage`·배낭 초기 위치 복원, `GetVisualWindowDurationSeconds()` 500ms 타이머 기반 `StartTurnVisualPlayback`/`StopTurnVisualPlayback` 비주얼 이벤트 디스패치, 내부 전용 API `protected` + `WITH_AUTOMATION_TESTS friend class` 격리), `UBBMCombatSimulator` (`ApplyItemGrantedEffects`/`RemoveItemGrantedEffects`, 4단계 피해 해결 `ResolveDamage`/`ResolveGainArmor`)
- **타일 맵 참조**: `ABBM1DTileMapActor`·`EBBMCombatLane`·`EBBMLaneShiftDirection`·`FBBM1DCombatLane`은 `Source/BBM/Stage/`(`04_BBM_Level_Stage_and_Save.md`)로 이관되었으며, `BBMCombatTypes.h`가 `Stage/BBMStageTypes.h`를 포함해 참조함
- **전투 태그 체계**: `BBMStatusTags`, `BBMAnimationTags`, `BBMSetByCallerTags`

## 2. 전투 큐 모델 (설계/구현 대상 구조체)
- `FBBMSimulationBeatQueues`: 단일 비트 내 6대 실행 범주 큐 배열(`PhaseQueues[6]`, `GetQueue(EBBMActionCategory)`, `Reset()`)

## 3. 전투원 폰 · 애니메이션 · GAS · 팀 (`Source/BBM/Combat/{Pawn,Animation,GAS,Team}/`)
- **전투원 (`Pawn/`)**: `ABBMCombatantBase`(`IBBMRailActorInterface` 구현, ASC/AttributeSet 보유, `InitialStatsCurveTable`, `InitializeStatsWithCurveTable`, `LaneIndex`, `bIsAlly`, `IsDead`), `ABBMPlayerMerchantBase`(`CurrentGold`, `ApplyRunSaveData`, `GenerateBeatSequenceFromInventory` 무기 `UsedItemStorage` 이관·소모품 1스택 `PopEntry()` 차감, `ClearBeatSequence`, `HasUsableCombatItemsInInventory`), `BBMAICombatantBase`, 정의 에셋(`UBBMCombatantDefinition` ← `UBBMRailActorDefinition`, `UBBMAICombatantDefinition` `ItemPoolOverride` `Optional` 번들, `UBBMPlayerCharacterDefinition` `GetInventoryDefinition`/`GetStartRegionDefinition` 비로드 `TSoftObjectPtr` Getter 및 `StartRegionDefinition` `Optional` 번들 분리), 동적 애님 레이어(`LinkAnimLayerByTag`/`UnlinkAnimLayerByTag`) 및 `StartDissolve` (`CoreRedirects` 구 `BBMCharacterDefinition` 호환)
- **애니메이션 (`Animation/`)**: `UBBMCombatantAnimInstance` (태그 기반 AnimLayer 매핑)
- **GAS (`GAS/`)**: `UBBMAttributeSet`(`Health`, `MaxHealth`, `Armor`, `TurnArmor`, `AttackPower`, `DefensePower`), 공격/방어 강화 GE(`UBBMAttackPowerEnhancementEffect`, `UBBMDefensePowerEnhancementEffect`), `AbilitySystemGlobals` 동적 `CompositeCurveTable` 스탯 초기화(`FAttributeSetInitterDiscreteLevels`)
- **팀 판별 (`Team/`)**: `GenericTeamId` 팀 관계 타입(`BBMTeamTypes`)
