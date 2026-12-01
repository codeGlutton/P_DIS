# 현재 다중 명령 작업 진행 현황 (`Docs/Progress`)

여러 명령·세션에 걸쳐 순차 진행되는 작업의 **현재 진행 상태와 남은 단계**를 기록하는 단일 진행 문서임.
- **갱신 시점**: [sync-project-docs](file:///e:/Unreal/P_AI_Inven/DIS/.agents/skills/sync-project-docs/SKILL.md) 마지막 단계에서 갱신함.
- **완료·취소 시 정리**: 모든 단계가 완료되거나 작업이 취소되면 아래 `## 활성 작업` 내용을 비워 대기 상태로 되돌림.

---

## 활성 작업

### 4비트 전략 전투 & 3D 8타일 점등 규격 전환 (`IN_PROGRESS`)
- **목표**: 무제한 전략 준비, 최대 `4비트`(비트당 `2초`, `500ms×4`), `3D 전장 8타일(좌3+중앙2+우3)` 우→좌 2칸 누적 점등(턴 해결 후 소등), 무기 분리 보관(`UsedItemStorage`) 및 1턴 휴식 리롤 규격을 기획 → 프로토타입 → C++/UI/테스트 순으로 일관되게 반영함.
- **단계별 진행 현황**:
  - [x] **1단계 — 기획 · 디자인 · 룰 · 로드맵 문서 개편**: [01_Game_Overview.md](file:///e:/Unreal/P_AI_Inven/DIS/Docs/GDD/01_Game_Overview.md), [02_Inventory_and_Item_Profiles.md](file:///e:/Unreal/P_AI_Inven/DIS/Docs/GDD/02_Inventory_and_Item_Profiles.md), [03_Combat_Mechanics.md](file:///e:/Unreal/P_AI_Inven/DIS/Docs/GDD/03_Combat_Mechanics.md), [04_Turn_Lifecycle_and_States.md](file:///e:/Unreal/P_AI_Inven/DIS/Docs/GDD/04_Turn_Lifecycle_and_States.md), [01_Character_and_World_Visuals.md](file:///e:/Unreal/P_AI_Inven/DIS/Docs/Design/01_Character_and_World_Visuals.md), [04_UI_Combat_HUD.md](file:///e:/Unreal/P_AI_Inven/DIS/Docs/Design/04_UI_Combat_HUD.md), [03_BBM_Combat_and_GAS.md](file:///e:/Unreal/P_AI_Inven/DIS/Docs/Architecture/03_BBM_Combat_and_GAS.md), [04_BBM_Level_Stage_and_Save.md](file:///e:/Unreal/P_AI_Inven/DIS/Docs/Architecture/04_BBM_Level_Stage_and_Save.md), [08_Roadmap_and_Milestones.md](file:///e:/Unreal/P_AI_Inven/DIS/Docs/Architecture/08_Roadmap_and_Milestones.md), [game-design-guide.md](file:///e:/Unreal/P_AI_Inven/DIS/.agents/rules/game-design-guide.md), [art-design-guide.md](file:///e:/Unreal/P_AI_Inven/DIS/.agents/rules/art-design-guide.md) 최신화 완료.
  - [x] **2단계 — 웹 프로토타입 동기화 ([20261129](file:///e:/Unreal/P_AI_Inven/DIS/AIBuild/Prototype/20261129/index.html))**: `8초 준비 타이머` 제거(무제한 전략 준비), 별도 상단 4타일 UI 제거 후 통합 `8타일 1D 전장(좌3+중앙2+우3)` 우→좌 2칸 단일 동일 발광 누적 점등(턴 해결 후 다음 준비 진입 또는 조기 종료 시 일괄 소등)·`1D 거리 보정` 배지·배낭 발동 아이템 하이라이트 반영 완료.
  - [ ] **3단계 — C++ 런타임 · WBP UI · `DISTest` 구현 (진행 중)**:
    - [x] **3-1 완료 — `UBBMGlobalSettings` · `ABBM1DTileMapActor` · 동적 비트 상한 전환**: `MaxBeatsPerTurn`(4)·`BeatDurationSeconds`(2.0초)·`ArenaTilesPerBeatMultiplier`(2배, 최대 무제한)·`CenterReservedTileCount`(2칸, `Min` 클램프/대칭 보정) 추가, `ABBM1DTileMapActor` 중앙 포함 8타일 및 `CustomData[0]` 누적 점등 API 구현, `BBMBeatTypes`·`BBMCombatManagerSubsystem`·`BBMPlayerMerchantBase`·`BBMAICombatantDefinition`·`BBMBeatSequenceCustomization` `8`비트 하드코딩 제거 및 `DIS.BBM.*` 64건 테스트 통과.
    - [x] **3-2 완료 — `UsedItemStorage` · 초기 배치 스냅샷 · 1스택 소모품 차감 · 리롤 시뮬레이션 · 타이머 비트 연출 C++ 코어**: `UBBMInventoryComponent`(`UsedItemStorage`, `InitialItemPlacements` 스냅샷·초기 위치 복원), `ABBMPlayerMerchantBase`(무기 이관, 소모품 1스택 `PopEntry()` 차감, `ClearBeatSequence`, `HasUsableCombatItemsInInventory`), `UBBMCombatManagerSubsystem`(`ExecuteTurnSimulation` 통합·`ExecuteRerollTurn` 리롤 1턴 휴식·승리 시 무기 복원·`StartTurnVisualPlayback`/`StopTurnVisualPlayback` 500ms 타이머 점등 연동), `ABBM1DTileMapActor`(`LitOverlayColor`/`UnlitOverlayColor` 동적 머티리얼 파라미터·`CustomData[0]` 연동) 구현 및 `DIS.BBM.*` 67건 테스트 전부 통과.
    - [ ] **3-3 잔여 — 전투 HUD WBP UI 및 GameMode/애니메이션·사운드 바인딩**: 무제한 전략 준비/전투 HUD WBP, 리롤 버튼 UI, `OnVisualWindowStep`/`OnTurnVisualPlaybackFinished` UI·애니메이션·사운드 바인딩.
- **다음 이어할 작업**: 3-3단계(전투 HUD WBP UI 및 GameMode·애니메이션·사운드 바인딩) 구현.
