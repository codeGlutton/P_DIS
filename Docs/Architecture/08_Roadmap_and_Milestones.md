# 08. 개발 로드맵 및 마일스톤 현황 (Roadmap & Milestones)

기존 GDD 테크니컬 문서에서 개발 아키텍처 영역으로 분리·이관한 단계별 개발 마일스톤 목록임.

## 기반 마일스톤: 아이템 프로파일 아키텍처 및 사후 보관 데이터 규격
- [x] DIS `UDISItemDefinition::MaxDurability` 기본값 `0.0f`(내구도 무제한) 전환 및 `FDISItemTypeProfile::bOverrideCustomData` 선택적 상속 구조 구현.
- [x] BBM 3대 아이템 프로파일(`Weapon` 6종 — 방패 포함, `Equipment` 4종 — 전투당 1회 사용 후 별도 칸 보관, `Consumable` 3종 — 기본 5스택 및 사용 후 소멸) 네이티브 태그 및 `FBBMItemTypeCustomData` 구현.
- [x] BBM 아이템 비트 시퀀스(점유 칸 수와 동일한 Beats 배열 및 `IsDataValid` 검증), 링크드 애님 레이어(`LinkedAnimLayers`), 상품 가격(`Price`), `TInstancedStruct` 기반 `FBBMBeatAction` 및 4대 윈도우 애니메이션 구성(`FBBMBeatAnimationConfig`) 구현.
- [x] 단위 테스트: 프로파일 계층 상속/Override 검증, 장비 별도 보관 칸 이관 및 소모품 5스택 소진 검증, 비트 수/타일 점유 수 일치 및 애님 레이어 유효성 검증.

## GAS 캐릭터 스탯 및 교전 해결기 마일스톤
- [x] GAS 플러그인 의존성 활성화 및 BBM 5대 핵심 어트리뷰트(`Health`, `MaxHealth`, `Armor`, `AttackPower`, `DefensePower`) `UBBMAttributeSet` 구현.
- [x] `UBBMItemEntry` 런타임 가변 비트(`DynamicBeats`) 및 동적 Granted GE(`DynamicGrantedEffects`) 소유 및 강화 인터페이스 구현.
- [x] `ABBMCombatantBase` 전투원 액터에 ASC 및 AttributeSet 장착, `CompositeCurveTable` / `UCurveTable` 기반 레벨별 스탯 주입 파이프라인(`FAttributeSetInitterDiscreteLevels`) 구현.
- [x] `UBBMCombatSimulator` 비트 단위 아이템 GE 부여/해제 및 4단계 피해 해결기(`ResolveDamage`, `ResolveGainArmor`) 구현.
- [x] 단위 테스트: `DIS.BBM.Combat.*` 3종 테스트 추가 (CompositeCurveTable 스탯 초기화, 비트 아이템 GE 라이프사이클 원복, 4단계 교전 피해 해결 파이프라인 통과).

## 마일스톤 1: 1D 전투 데이터 모델 및 비트 큐 분배기
- [ ] `EBBMTargetScope`, `EBBMActionCategory`, `FBBMActionEffect`, `FBBMSimulationBeatQueues` 구조체 구현.
- [ ] `UBBMCombatSimulator` 큐 분배기 구현 (캐릭터 미분류 데이터 → 6대 큐 분배 및 주인공-적 정렬).
- [ ] 단위 테스트: 6대 큐 정렬 검증, 사망자 큐 스킵 검증, 조기 종료 플러시 검증.

## 마일스톤 2: 턴 라이프사이클 및 전략 준비·리롤 상태 머신
- [x] `UBBMInventoryComponent` 사용 무기 분리 보관(`UsedItemStorage`), 전투 시작 배치 스냅샷(`CaptureInitialItemPlacements`), 리롤/전투 승리 시 초기 위치 복귀(`RestoreUsedItemsAndInventoryToInitialPositions`), `ABBMPlayerMerchantBase` 소모품 1스택 차감·무기 이관, `UBBMCombatManagerSubsystem::ExecuteRerollTurn` 구현 완료.
- [ ] `ABBMGameModeBase` 무제한 전략 준비 및 `턴 시작` / `리롤(1턴 휴식)` 턴 루프(GameMode/WBP UI 연동) 구현.
- [ ] 하단 4비트 듀얼 프리뷰 위젯과의 실시간 동기화.

## 마일스톤 3: 4비트 전투 시뮬레이션 및 교전 해결기
- [ ] 6대 페이즈 순차 실행기 (이동 → 선버프 → 방어 → 데미지 → 후버프 → 후이동).
- [ ] 패링(0 피해) / 가드(방어도 차감) / 직격 판정기.
- [ ] 턴 종료 독/화상 상태이상 틱 및 스택 차감기.

## 마일스톤 4: 4분할 비주얼 연출 및 3D 8타일 바닥 점등 동기화
- [x] `UBBMGlobalSettings` 비트·전장 설정(`MaxBeatsPerTurn`, `BeatDurationSeconds`, `ArenaTilesPerBeatMultiplier`, `CenterReservedTileCount`) 및 `ABBM1DTileMapActor` 중앙 포함 통합 타일·`LitOverlayColor`/`UnlitOverlayColor` 동적 머티리얼 파라미터·`CustomData[0]` 우→좌 누적 점등(`SetBeatLitProgress`/`ClearAllLitTiles`) 구현.
- [x] `UBBMCombatManagerSubsystem` 1비트 4등분(`GetVisualWindowDurationSeconds()`, 기본 2초/4 = 500ms) 서브비트 윈도우 기반 타이머 재생기(`StartTurnVisualPlayback`/`StopTurnVisualPlayback`) 및 타일 점등·일괄 소등 자동 연동 구현.
- [ ] 전투 HUD WBP UI 및 서브비트 애니메이션·사운드 블루프린트 바인딩.
