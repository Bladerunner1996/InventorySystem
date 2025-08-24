// Fill out your copyright notice in the Description page of Project Settings.


#include "Widgets/Inventory/Spatial/Inv_InventoryGrid.h"

#include "Inventory.h"
#include "Blueprint/WidgetLayoutLibrary.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "InventoryManagement/Components/Inv_InventoryComponent.h"
#include "InventoryManagement/Utils/Inv_InventoryStatics.h"
#include "Items/Components/Inv_ItemComponent.h"
#include "Items/Fragments/Inv_FragmentTags.h"
#include "Items/Fragments/Inv_ItemFragment.h"
#include "Widgets/Inventory/GridSlots/Inv_GridSlot.h"
#include "Widgets/Inventory/HoverItem/Inv_HoverItem.h"
#include "Widgets/Inventory/SlottedItems/Inv_SlottedItem.h"
#include "Widgets/Utils/Inv_WidgetUtils.h"
#include "Widgets/ItemPopUp/Inv_ItemPopUp.h"

void UInv_InventoryGrid::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	ConstructGrid();

	InventoryComponent = UInv_InventoryStatics::GetInventoryComponent(GetOwningPlayer());
	InventoryComponent->OnItemAdded.AddDynamic(this, &ThisClass::AddItem);
	InventoryComponent->OnStackChange.AddDynamic(this, &ThisClass::AddStacks);
	InventoryComponent->OnInventoryMenuToggled.AddDynamic(this, &ThisClass::OnInventoryMenuToggled);
}

void UInv_InventoryGrid::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	const FVector2D CanvasPos = UInv_WidgetUtils::GetWidgetPosition(CanvasPanel); // 获取CanvasPanel在视口中的位置
	const FVector2D MousePos = UWidgetLayoutLibrary::GetMousePositionOnViewport(GetOwningPlayer());  // 获取鼠标在视口中的位置

	// 如果鼠标离开了CanvasPanel，则不更新TileParameters
	if (CursorExitedCanvas(CanvasPos, UInv_WidgetUtils::GetWidgetSize(CanvasPanel), MousePos))
	{
		bMouseWithinCanvas = false;
		return;
	}
	UpdateTileParameters(CanvasPos, MousePos);
}

// 计算鼠标所在网格位置、象限，处理网格高光，记录当前的upperleftIndex
void UInv_InventoryGrid::UpdateTileParameters(const FVector2D& CanvasPosition, const FVector2D& MousePosition)
{
	if (!bMouseWithinCanvas) return;  // 如果鼠标不在Canvas内，直接返回
	
	// 计算鼠标所在的网格坐标
	const FIntPoint HoveredTileCoordinates = CalculateHoveredCoordinates(CanvasPosition, MousePosition);

	// 更新 TileParameters
	LastTileParameters = TileParameters;
	TileParameters.TileCoordinats = HoveredTileCoordinates;
	TileParameters.TileIndex = UInv_WidgetUtils::GetIndexFromPosition(HoveredTileCoordinates, Columns);
	TileParameters.TileQuadrant = CalculateTileQuadrant(CanvasPosition, MousePosition);

	// 网格高光
	OnTileParametersUpdated(TileParameters);
}

FIntPoint UInv_InventoryGrid::CalculateHoveredCoordinates(const FVector2D& CanvasPosition, const FVector2D& MousePosition) const
{
	return FIntPoint{
		static_cast<int32>(FMath::FloorToInt((MousePosition.X - CanvasPosition.X) / TileSize)),
		static_cast<int32>(FMath::FloorToInt((MousePosition.Y - CanvasPosition.Y) / TileSize))
	};
}

// 计算鼠标所在的象限
EInv_TileQuadrant UInv_InventoryGrid::CalculateTileQuadrant(const FVector2D& CanvasPosition, const FVector2D& MousePosition) const
{
	// 余数计算鼠标在当前Tile内的相对位置
	const float TileLocalX = FMath::Fmod(MousePosition.X - CanvasPosition.X, TileSize);
	const float TileLocalY = FMath::Fmod(MousePosition.Y - CanvasPosition.Y, TileSize);
	
	const bool bIsTop = TileLocalY < TileSize / 2.f; // Top if Y is in the upper half
	const bool bIsLeft = TileLocalX < TileSize / 2.f; // Left if X is in the left half

	EInv_TileQuadrant HoveredTileQuadrant{EInv_TileQuadrant::None};
	if (bIsTop && bIsLeft) HoveredTileQuadrant = EInv_TileQuadrant::TopLeft;
	else if (bIsTop && !bIsLeft) HoveredTileQuadrant = EInv_TileQuadrant::TopRight;
	else if (!bIsTop && bIsLeft) HoveredTileQuadrant = EInv_TileQuadrant::BottomLeft;
	else if (!bIsTop && !bIsLeft) HoveredTileQuadrant = EInv_TileQuadrant::BottomRight;

	return HoveredTileQuadrant;
}

// 网格高亮
void UInv_InventoryGrid::OnTileParametersUpdated(const FInv_TileParameters& Parameters)
{
	if (!IsValid(HoverItem)) return;

	// Get Hover Item's dimensions
	const FIntPoint Dimensions = HoverItem->GetGridDimensions();
	
	// 计算高亮格子的起始坐标
	const FIntPoint StartingCoordinate = CalculateStartingCoordinate(Parameters.TileCoordinats, Dimensions, Parameters.TileQuadrant);
	ItemDropIndex = UInv_WidgetUtils::GetIndexFromPosition(StartingCoordinate, Columns);

	// 检查鼠标悬停位置是否有空间，或有什么item
	CurrentQueryResult = CheckHoverPosition(StartingCoordinate, Dimensions);

	if (CurrentQueryResult.bHasSpace)  // 有空间，高亮格子并返回
	{
		HighlightSlots(ItemDropIndex, Dimensions);
		return;
	}
	// 没空间，取消上一次高亮
	UnHighlightSlots(LastHighlightedIndex, LastHighlightedDimensions);

	// 如果是因为一个item挡住了空间，item占的格子变灰，表示可以交换或合并
	if (CurrentQueryResult.ValidItem.IsValid() && GridSlots.IsValidIndex(CurrentQueryResult.UpperLeftIndex))
	{
		const FInv_GridFragment* GridFragment = GetFragment<FInv_GridFragment>(CurrentQueryResult.ValidItem.Get(), FragmentTags::GridFragment);  // 获取占用格子的item grid fragment
		if (!GridFragment) return;

		ChangeHoverType(CurrentQueryResult.UpperLeftIndex, GridFragment->GetGridSize(), EInv_GridSlotState::GrayedOut);
	}
}

// 计算高亮格子的起始坐标
FIntPoint UInv_InventoryGrid::CalculateStartingCoordinate(const FIntPoint& Coordinate, const FIntPoint& Dimensions, const EInv_TileQuadrant Quadrant) const
{
	// widget边长奇数偶数不一样，widget中心，奇数跨格子变，偶数跨象限变
	// 宽或者高为偶数时，鼠标变了象限，起始坐标会+1
	const int32 HasEvenWidth = Dimensions.X % 2 == 0 ? 1 : 0;
	const int32 HasEvenHeight = Dimensions.Y % 2 == 0 ? 1 : 0;

	FIntPoint StartingCoord;
	switch (Quadrant)
	{
	case EInv_TileQuadrant::TopLeft:
		StartingCoord.X = Coordinate.X - FMath::FloorToInt(0.5f * Dimensions.X);
		StartingCoord.Y = Coordinate.Y - FMath::FloorToInt(0.5f * Dimensions.Y);
		break;
	case EInv_TileQuadrant::TopRight:
		StartingCoord.X = Coordinate.X - FMath::FloorToInt(0.5f * Dimensions.X) + HasEvenWidth;
		StartingCoord.Y = Coordinate.Y - FMath::FloorToInt(0.5f * Dimensions.Y);
		break;
	case EInv_TileQuadrant::BottomLeft:
		StartingCoord.X = Coordinate.X - FMath::FloorToInt(0.5f * Dimensions.X);
		StartingCoord.Y = Coordinate.Y - FMath::FloorToInt(0.5f * Dimensions.Y) + HasEvenHeight;
		break;
	case EInv_TileQuadrant::BottomRight:
		StartingCoord.X = Coordinate.X - FMath::FloorToInt(0.5f * Dimensions.X) + HasEvenWidth;
		StartingCoord.Y = Coordinate.Y - FMath::FloorToInt(0.5f * Dimensions.Y) + HasEvenHeight;
		break;
	default:
		UE_LOG(LogInventory, Error, TEXT("Invalid Quadrant."))
		return FIntPoint(-1, -1);
	}
	return StartingCoord;
}

FInv_SpaceQueryResult UInv_InventoryGrid::CheckHoverPosition(const FIntPoint& Position, const FIntPoint& Dimensions)
{
	FInv_SpaceQueryResult Result;
	
	// 是否超过网格边界？
	if (!IsInGridBounds(UInv_WidgetUtils::GetIndexFromPosition(Position, Columns), Dimensions)) return Result;

	Result.bHasSpace = true;
	
	// 检查范围内是否只有一个item，只用检查所有有item的gridslot的UpperLeftIndex是否相同
	TSet<int32> OccupiedUpperLeftIndices;
	UInv_InventoryStatics::ForEach2D(GridSlots, UInv_WidgetUtils::GetIndexFromPosition(Position, Columns), Dimensions, Columns, [&](const UInv_GridSlot* GridSlot)
	{
		if (GridSlot->GetInventoryItem().IsValid())
		{
			OccupiedUpperLeftIndices.Add(GridSlot->GetUpperLeftIndex()); // 把物品的UpperLeftIndex添加到Set中
			Result.bHasSpace = false;
		}
	});
	
	// TSet里只有一个元素，说明只有一个item在这个范围内，可以交换或合并
	if (OccupiedUpperLeftIndices.Num() == 1)
	{
		const int32 Index = *OccupiedUpperLeftIndices.CreateConstIterator();  // CreateConstIterator() 返回一个迭代器，指向Set中的第一个元素
		Result.ValidItem = GridSlots[Index]->GetInventoryItem();
		Result.UpperLeftIndex = Index;
	}

	return Result;
}

// 鼠标离开了CanvasPanel
bool UInv_InventoryGrid::CursorExitedCanvas(const FVector2D& BoundaryPos, const FVector2D& BoundarySize, const FVector2D& Location)
{
	bLastMouseWithinCanvas = bMouseWithinCanvas;
	bMouseWithinCanvas = UInv_WidgetUtils::IsWithinBounds(BoundaryPos, BoundarySize, Location);
	if (!bMouseWithinCanvas && bLastMouseWithinCanvas)
	{
		UnHighlightSlots(LastHighlightedIndex, LastHighlightedDimensions);
		return true;
	}
	return false;
}

void UInv_InventoryGrid::HighlightSlots(const int32 Index, const FIntPoint& Dimensions)
{
	if (!bMouseWithinCanvas) return;
	UnHighlightSlots(LastHighlightedIndex, LastHighlightedDimensions);   // 取消上一帧高亮的格子，其实是刷新一下高亮的格子
	UInv_InventoryStatics::ForEach2D(GridSlots, Index, Dimensions, Columns, [&](UInv_GridSlot* GridSlot)
	{
		GridSlot->SetOccupiedTexture();
	});
	LastHighlightedDimensions = Dimensions;
	LastHighlightedIndex = Index;
}

void UInv_InventoryGrid::UnHighlightSlots(const int32 Index, const FIntPoint& Dimensions)
{
	UInv_InventoryStatics::ForEach2D(GridSlots, Index, Dimensions, Columns, [&](UInv_GridSlot* GridSlot)
	{
		if (GridSlot->IsAvailable())  // 如果格子是空的，设为未占用纹理（取消高亮）
		{
			GridSlot->SetUnoccupiedTexture();
		}
		else       // 如果格子是占用的，设为占用纹理（高亮）
		{
			GridSlot->SetOccupiedTexture();
		}
	});
}

// 根据格子的state，改变格子的纹理
void UInv_InventoryGrid::ChangeHoverType(const int32 Index, const FIntPoint& Dimensions, EInv_GridSlotState GridSlotState)
{
	UnHighlightSlots(LastHighlightedIndex, LastHighlightedDimensions);
	UInv_InventoryStatics::ForEach2D(GridSlots, Index, Dimensions, Columns, [State = GridSlotState](UInv_GridSlot* GridSlot)
	{
		switch (State)
		{
		case EInv_GridSlotState::Occupied:
			GridSlot->SetOccupiedTexture();
			break;
		case EInv_GridSlotState::Unoccupied:
			GridSlot->SetUnoccupiedTexture();
			break;
		case EInv_GridSlotState::GrayedOut:
			GridSlot->SetGrayedOutTexture();
			break;
		case EInv_GridSlotState::Selected:
			GridSlot->SetSelectedTexture();
			break;
		}
	});

	LastHighlightedIndex = Index;
	LastHighlightedDimensions = Dimensions;
}

FInv_SlotAvailabilityResult UInv_InventoryGrid::HasRoomForItem(const UInv_ItemComponent* ItemComponent)
{
	return HasRoomForItem(ItemComponent->GetItemManifest());
}

FInv_SlotAvailabilityResult UInv_InventoryGrid::HasRoomForItem(const UInv_InventoryItem* Item, const int32 StackAmountOverride)
{
	return HasRoomForItem(Item->GetItemManifest(), StackAmountOverride);
}

FInv_SlotAvailabilityResult UInv_InventoryGrid::HasRoomForItem(const FInv_ItemManifest& Manifest, const int32 StackAmountOverride)
{
	FInv_SlotAvailabilityResult Result;
	
	// Item是否可以堆叠
	const FInv_StackableFragment* StackableFragment = Manifest.GetFragmentOfType<FInv_StackableFragment>();  // 这里用了自定义的模板函数找Manifest中有没有 Stackable Fragment
	Result.bStackable = StackableFragment != nullptr;
	// 每组最多能堆叠多少个，一共有多少个
	const int32 MaxStackSize = StackableFragment ? StackableFragment->GetMaxStackSize() : 1;
	int32 AmountToFill = StackableFragment ? StackableFragment->GetStackCount() : 1;

	if (StackAmountOverride !=-1 && Result.bStackable)
	{
		AmountToFill = StackAmountOverride;  // 如果有传入StackAmountOverride，意味着是切格子时传入的HoverItem的Stack，使用它来覆盖原来的数量
	}

	TSet<int32> CheckedIndices;  // 已检查的索引集合，避免重复检查（因为ItemWidget是2D的，遍历Array时用Set避免重复检查）
	// 对于每个格子遍历：
	for (const auto& GridSlot : GridSlots)
	{
		// 物品拾取完了，就跳出循环， 注意这个AmountToFill是item总数量 和 FInv_SlotAvailability.AmountToFill 不是同一个东西
		if (AmountToFill == 0) break;
		
		// 这个格子已经检查过了，就跳过
		if (CheckedIndices.Contains(GridSlot->GetTileIndex())) continue;

		const FInv_GridFragment* GridFragment = Manifest.GetFragmentOfType<FInv_GridFragment>();
		const FIntPoint Dimensions = GridFragment ? GridFragment->GetGridSize() : FIntPoint(1, 1);  // 是否有Grid片段
		// 物品是否超过格子边界
		if (!IsInGridBounds(GridSlot->GetTileIndex(), Dimensions))
		{
			continue;  
		}

		// 检查从这个格子起始是否有空间放得下
		TSet<int32> TentativelyClaimed;  // 暂时声明的索引集合，用于存储可能的索引
		if (!HasRoomAtIndex(GridSlot, Dimensions, CheckedIndices, TentativelyClaimed, Manifest.GetItemTag(), MaxStackSize))
		{
			continue;     // 没有足够空间时，下一次循环检查下一个格子。此时 TentativelyClaimed 清空了。
		}
		
		// 本格有多少要填充, Min(当前格子剩余空间, 要填充的数量)
		const int32 AmountToFillInSlot = DetermineFillAmountForSlot(Result.bStackable, MaxStackSize, AmountToFill, GridSlot);
		if (AmountToFillInSlot == 0) continue;

		CheckedIndices.Append(TentativelyClaimed);   // 到这说明ForEach2D都成功了，有足够空间，把这一块空间标记为已占用，避免重复检查
		
		// 更新剩余空间 amount to fill
		Result.TotalRoomToFill += AmountToFillInSlot;  // TotalRoomToFill可填充的总数，每遍历出 一组有效的格子 都会递增
		Result.SlotAvailabilities.Emplace(    // Emplace 原地构造
			FInv_SlotAvailability{  // 这里第一个参数是不是不用判断？既然能通过 HasRoomAtIndex 说明这个格子是空的，或者是左上角格子
				/*GridSlot->GetInventoryItem().IsValid() ? GridSlot->GetUpperLeftIndex() : GridSlot->GetTileIndex(),*/
				GridSlot->GetTileIndex(),
				Result.bStackable ? AmountToFillInSlot : 0,
				GridSlot->GetInventoryItem().IsValid()
			}
		); // Result.SlotAvailabilities 包含了所有需要更改的起始格

		AmountToFill -= AmountToFillInSlot;
		Result.Remainder = AmountToFill;  // 还剩多少没拾取
		if (AmountToFill == 0) return Result;  // 物品拾取完了，返回结果
	}
	return Result;
}

// 从一个格子开始，检查这个格子和范围内所有格子，是否可能成为这个物品占用的格子。
// 注意ForEach2D，一旦有一个格子不符合条件，就返回false
bool UInv_InventoryGrid::HasRoomAtIndex(const UInv_GridSlot* GridSlot,
										const FIntPoint& Dimensions,
										const TSet<int32>& CheckedIndices,
										TSet<int32>& OutTentativelyClaimed,
										const FGameplayTag& ItemTag,
										const int32 MaxStackSize)
{
	// 有没有空间能放下
	bool bHasRoomAtIndex = true;
	UInv_InventoryStatics::ForEach2D(GridSlots, GridSlot->GetTileIndex(), Dimensions, Columns, [&](const UInv_GridSlot* SubGridSlot)
	{
		if (CheckSlotConstraints(GridSlot, SubGridSlot, CheckedIndices, /*OutTentativelyClaimed, */ ItemTag, MaxStackSize))
		{
			OutTentativelyClaimed.Add(SubGridSlot->GetTileIndex()); // 如果符合条件，加入暂时TSet集合
		}
		else
		{
			bHasRoomAtIndex = false;
		}
	});

	return bHasRoomAtIndex;
}

// 检查这个格子有没有可能: 要么是空的；要么是非空但是左上角起始；加入TSet<int32> TentativelyClaimed
bool UInv_InventoryGrid::CheckSlotConstraints(const UInv_GridSlot* GridSlot,
											  const UInv_GridSlot* SubGridSlot,
											  const TSet<int32>& CheckedIndices,
										      /*TSet<int32>& OutTentativelyClaimed,*/
											  const FGameplayTag& ItemTag,
											  const int32 MaxStackSize) const
{
	// 是否是已检查的索引
	if (CheckedIndices.Contains(SubGridSlot->GetTileIndex())) return false;
	// 是否已有Item
	if (!SubGridSlot->GetInventoryItem().IsValid())
	{
		// OutTentativelyClaimed.Add(SubGridSlot->GetTileIndex());   // 空的，加入暂时TSet集合。这句多余
		return true;
	}
	// 非空：是否是起始左上角格子
	if (GridSlot->GetTileIndex() != SubGridSlot->GetTileIndex()) return false;  // 不是左上角格子，返回false，因为不能icon重叠
	// 是否可以堆叠
	const UInv_InventoryItem* SubItem = SubGridSlot->GetInventoryItem().Get();
	if (!SubItem->IsStackable()) return false;
	// 是否和要拾取的Item匹配 
	if (!SubItem->GetItemManifest().GetItemTag().MatchesTagExact(ItemTag))
	{
		return false;
	}
	// 如果匹配，是否达到Item最大堆叠数
	if (GridSlot->GetStackCount() >= MaxStackSize) return false;
	
	return true;
}

bool UInv_InventoryGrid::IsInGridBounds(const int32 StartIndex, const FIntPoint& ItemDimensions) const
{
	if (StartIndex<0 || StartIndex >= GridSlots.Num()) return false;
	const int32 EndColumn = StartIndex % Columns + ItemDimensions.X;  // 计算结束列
	const int32 EndRow = StartIndex / Columns + ItemDimensions.Y;  // 计算结束行
	return EndColumn <= Columns && EndRow <= Rows;  // 检查是否在网格范围内
}

int32 UInv_InventoryGrid::DetermineFillAmountForSlot(const bool bStackable, const int32 MaxStackSize, const int32 AmountToFill, const UInv_GridSlot* GridSlot) const
{
	if (!bStackable) return 1;  // 不可堆叠，返回1

	const int32 CurrentStack = GridSlot->GetStackCount();
	const int32 RoomInStack = MaxStackSize - CurrentStack;  // 当前格子堆叠中的剩余空间
	return FMath::Min(RoomInStack, AmountToFill);  // 返回可填充的最小值
}

int32 UInv_InventoryGrid::GetStackAmount(const UInv_GridSlot* GridSlot) const
{
	int32 CurrentSlotStackCount = GridSlot->GetStackCount();
	// 如果此格子设置了左上角索引(初始为INDEX_NONE) （也就是UpdateGridSlots中，走过ForEach2D。只有左上角的格子存储了堆叠数）
	if (const int32 UpperLeftIndex = GridSlot->GetUpperLeftIndex(); UpperLeftIndex != INDEX_NONE)
	{
		UInv_GridSlot* UpperLeftGridSlot =GridSlots[UpperLeftIndex];
		CurrentSlotStackCount = UpperLeftGridSlot->GetStackCount();  // 获取左上角格子的堆叠数
	}
	return CurrentSlotStackCount;
}

bool UInv_InventoryGrid::IsRightClick(const FPointerEvent& MouseEvent) const
{
	return MouseEvent.GetEffectingButton() == EKeys::RightMouseButton;
}

bool UInv_InventoryGrid::IsLeftClick(const FPointerEvent& MouseEvent) const
{
	return MouseEvent.GetEffectingButton() == EKeys::LeftMouseButton;
}

void UInv_InventoryGrid::PickUpInvItem(UInv_InventoryItem* Item, const int32 GridIndex)
{
	AssignHoverItem(Item, GridIndex, GridIndex);  // 创建一个HoverItem小部件
	RemoveItemFromGrid(Item, GridIndex);// 移除当前格子的SlottedItem控件
}

// 创建HoverItem小部件，并设置其属性
void UInv_InventoryGrid::AssignHoverItem(UInv_InventoryItem* Item, const int32 GridIndex, const int32 PreviousGridIndex)
{
	AssignHoverItem(Item);
	HoverItem->SetPreviousGridIndex(PreviousGridIndex);  // 设置索引
	HoverItem->UpdateStackCount(Item->IsStackable()? GetStackAmount(GridSlots[GridIndex]):0);  // 设置堆叠数
}


void UInv_InventoryGrid::AssignHoverItem(UInv_InventoryItem* Item)
{
	if (!IsValid(HoverItem))
	{
		HoverItem = CreateWidget<UInv_HoverItem>(GetOwningPlayer(), HoverItemClass);
	}
	// 获得Item的Grid Fragment和Image Fragment
	const FInv_GridFragment* GridFragment = GetFragment<FInv_GridFragment>(Item, FragmentTags::GridFragment);
	const FInv_ImageFragment* ImageFragment = GetFragment<FInv_ImageFragment>(Item, FragmentTags::IconFragment);
	if (!GridFragment || !ImageFragment) return;

	const FVector2D DrawSize = GetDrawSize(GridFragment);

	// 设置图标
	FSlateBrush IconBrush;
	IconBrush.SetResourceObject(ImageFragment->GetIcon());
	IconBrush.DrawAs = ESlateBrushDrawType::Image;
	IconBrush.ImageSize = DrawSize * UWidgetLayoutLibrary::GetViewportScale(this);

	HoverItem->SetImageBrush(IconBrush);
	HoverItem->SetInventoryItem(Item);
	HoverItem->SetGridDimensions(GridFragment->GetGridSize());
	HoverItem->SetIsStackable(Item->IsStackable());

	GetOwningPlayer()->SetMouseCursorWidget(EMouseCursor::Default, HoverItem); // 设置鼠标光标为HoverItem小部件
}

// 把HoverItem放回格子
void UInv_InventoryGrid::PutHoverItemBack()
{
	if (!IsValid(HoverItem)) return;

	FInv_SlotAvailabilityResult Result = HasRoomForItem(HoverItem->GetInventoryItem(), HoverItem->GetStackCount());
	Result.Item = HoverItem->GetInventoryItem();

	AddStacks(Result);
	ClearHoverItem();
}

// 清空格子
void UInv_InventoryGrid::RemoveItemFromGrid(UInv_InventoryItem* Item, const int32 GridIndex)
{
	const FInv_GridFragment* GridFragment = GetFragment<FInv_GridFragment>(Item, FragmentTags::GridFragment);
	if (!GridFragment) return;
	// 清空格子
	UInv_InventoryStatics::ForEach2D(GridSlots, GridIndex, GridFragment->GetGridSize(), Columns, [&](UInv_GridSlot* GridSlot)
	{
		GridSlot->SetInventoryItem(nullptr);
		GridSlot->SetUpperLeftIndex(INDEX_NONE);
		GridSlot->SetUnoccupiedTexture();
		GridSlot->SetStackCount(0);
		GridSlot->SetAvailable(true);
	});
	// 移除 widget
	if (SlottedItems.Contains(GridIndex))
	{
		TObjectPtr<UInv_SlottedItem> FoundSlottedItem;
		SlottedItems.RemoveAndCopyValue(GridIndex, FoundSlottedItem);
		FoundSlottedItem->RemoveFromParent();
	}
}


void UInv_InventoryGrid::AddStacks(const FInv_SlotAvailabilityResult& Result)
{
	if (!MatchesCategory(Result.Item.Get())) return;
	for (const auto& Availability : Result.SlotAvailabilities)   // 对于Item可用性Result中每个可用槽位
	{
		if (Availability.bItemAtIndex)      // 对于已经有物品的格子，只需要更新堆叠数
		{
			const auto& GridSlot = GridSlots[Availability.Index];   // 为了获取当前格子的已有堆叠数（左上角）
			const auto& SlottedItem = SlottedItems.FindChecked(Availability.Index);  // 从TMap获取当前格子的SlottedItem控件
			SlottedItem->UpdateStackCount(GridSlot->GetStackCount() + Availability.AmountToFill); // 更新控件堆叠数
			GridSlot->SetStackCount(GridSlot->GetStackCount() + Availability.AmountToFill); // 更新格子堆叠数（必是左上角格子）
		}
		else // 对于没有物品的格子，创建新的SlottedItem widget
		{
			AddItemAtIndex(Result.Item.Get(), Availability.Index, Result.bStackable, Availability.AmountToFill); 
			UpdateGridSlots(Result.Item.Get(), Availability.Index, Result.bStackable, Availability.AmountToFill);  //
		}
	}
}

void UInv_InventoryGrid::OnSlottedItemClicked(int32 GridIndex, const FPointerEvent& MouseEvent)
{
	UInv_InventoryStatics::ItemUnHovered(GetOwningPlayer()); // 取消显示物品信息悬停框
	
	check(GridSlots.IsValidIndex(GridIndex));
	UInv_InventoryItem* ClickedInventoryItem = GridSlots[GridIndex]->GetInventoryItem().Get();
	
	// 如果没有Hover Item，左键点击，捡起物品
	if (!IsValid(HoverItem) && IsLeftClick(MouseEvent)) 
	{
		PickUpInvItem(ClickedInventoryItem, GridIndex);  // 创建HoverItem小部件，把从捡起的格子index记录在 previous GridIndex 中
		return;
	}
	// 没有Hover Item，右键点击，创建物品弹出菜单
	if (IsRightClick(MouseEvent))
	{
		CreateItemPopUp(GridIndex);
		return;
	}

	
	// 是否 Hovered 和 Clicked 是同一个Tag物品，是否可以堆叠
	if (IsSameStackable(ClickedInventoryItem))
	{
		const int32 ClickedStackCount = GridSlots[GridIndex]->GetStackCount();
		const FInv_StackableFragment* StackableFragment = ClickedInventoryItem->GetItemManifest().GetFragmentOfType<FInv_StackableFragment>();
		const int32 MaxStackSize = StackableFragment->GetMaxStackSize();
		const int32 RoomInClickedSlot = MaxStackSize - ClickedStackCount;
		const int32 HoveredStackCount = HoverItem->GetStackCount();
		
		// 堆叠已经满了，且手里hover的堆叠数没满
		if (ShouldSwapStackCounts(RoomInClickedSlot, HoveredStackCount, MaxStackSize))
		{
			SwapStackCounts(ClickedStackCount, HoveredStackCount, GridIndex);
			return;
		}
		
		// 堆叠没满，且能乘下
		if (ShouldConsumeHoverItemStacks(HoveredStackCount, RoomInClickedSlot))
		{
			ConsumeHoverItemStacks(ClickedStackCount, HoveredStackCount, GridIndex);
			return;
		}
		
		// 堆叠没满，且不能乘下
		if (ShouldFillInStack(RoomInClickedSlot, HoveredStackCount))
		{
			FillInStack(RoomInClickedSlot, HoveredStackCount - RoomInClickedSlot, GridIndex);
			return;
		}
		
		// Clicked slot已经满了，hover的也满了
		if (RoomInClickedSlot == 0)
		{
			return;
		}
	}
	
	// 手里hover一个item，且CurrentQueryResult有一个可交换的item
	if (CurrentQueryResult.ValidItem.IsValid())
	{
		SwapWithHoverItem(ClickedInventoryItem, GridIndex);   // 这里传进来的GridIndex是 CurrentQueryResult.UpperLeftIndex
	}
	
	
}

void UInv_InventoryGrid::SwapWithHoverItem(UInv_InventoryItem* ClickedInventoryItem, const int32 GridIndex)
{
	if (!IsValid(HoverItem)) return;  // 如果没有Hover Item，直接返回

	UInv_InventoryItem* TempInventoryItem = HoverItem->GetInventoryItem();
	const int32 TempStackCount = HoverItem->GetStackCount();
	const bool bTempIsStackable = HoverItem->IsStackable();

	// 把ClickedItem 设置为 HoverItem，并且继承 HoverItem 的 PreviousGridIndex（从哪格子捡起来的）
	AssignHoverItem(ClickedInventoryItem, GridIndex, HoverItem->GetPreviousGridIndex());
	RemoveItemFromGrid(ClickedInventoryItem, GridIndex);
	AddItemAtIndex(TempInventoryItem, ItemDropIndex, bTempIsStackable, TempStackCount);
	UpdateGridSlots(TempInventoryItem, ItemDropIndex, bTempIsStackable, TempStackCount);
}

bool UInv_InventoryGrid::ShouldSwapStackCounts(const int32 RoomInClickedSlot, const int32 HoveredStackCount, const int32 MaxStackSize) const
{
	return RoomInClickedSlot == 0 && HoveredStackCount < MaxStackSize;
}

void UInv_InventoryGrid::SwapStackCounts(const int32 ClickedStackCount, const int32 HoveredStackCount, const int32 Index)
{
	UInv_GridSlot* GridSlot = GridSlots[Index];
	GridSlot->SetStackCount(HoveredStackCount);

	UInv_SlottedItem* ClickedSlottedItem = SlottedItems.FindChecked(Index);
	ClickedSlottedItem->UpdateStackCount(HoveredStackCount);

	HoverItem->UpdateStackCount(ClickedStackCount);
}

bool UInv_InventoryGrid::ShouldConsumeHoverItemStacks(const int32 HoveredStackCount, const int32 RoomInClickedSlot) const
{
	return RoomInClickedSlot >= HoveredStackCount;
}

// 消耗所有悬停物品的堆叠数，删除悬停item
void UInv_InventoryGrid::ConsumeHoverItemStacks(const int32 ClickedStackCount, const int32 HoveredStackCount, const int32 Index)
{
	const int32 AmountToTransfer = HoveredStackCount;
	const int32 NewClickedStackCount = ClickedStackCount + AmountToTransfer;

	GridSlots[Index]->SetStackCount(NewClickedStackCount);
	SlottedItems.FindChecked(Index)->UpdateStackCount(NewClickedStackCount);
	ClearHoverItem();
	ShowCursor();

	const FInv_GridFragment* GridFragment = GridSlots[Index]->GetInventoryItem()->GetItemManifest().GetFragmentOfType<FInv_GridFragment>();
	const FIntPoint Dimensions = GridFragment ? GridFragment->GetGridSize() : FIntPoint(1, 1);
	HighlightSlots(Index, Dimensions);
}

bool UInv_InventoryGrid::ShouldFillInStack(const int32 RoomInClickedSlot, const int32 HoveredStackCount) const
{
	return RoomInClickedSlot < HoveredStackCount;
}

// 更新两个item的堆叠数
void UInv_InventoryGrid::FillInStack(const int32 FillAmount, const int32 Remainder, const int32 Index)
{
	UInv_GridSlot* GridSlot = GridSlots[Index];
	const int32 NewStackCount = GridSlot->GetStackCount() + FillAmount;

	GridSlot->SetStackCount(NewStackCount);

	UInv_SlottedItem* ClickedSlottedItem = SlottedItems.FindChecked(Index);
	ClickedSlottedItem->UpdateStackCount(NewStackCount);

	HoverItem->UpdateStackCount(Remainder);
}

// 创建物品弹出菜单
void UInv_InventoryGrid::CreateItemPopUp(const int32 GridIndex)
{
	UInv_InventoryItem* RightClickedItem = GridSlots[GridIndex]->GetInventoryItem().Get();
	if (!IsValid(RightClickedItem)) return;
	if (IsValid(GridSlots[GridIndex]->GetItemPopUp())) return;  // 已经有弹出菜单了，直接返回，避免一直右键创建新菜单。这里的弱指针要是没有手动置空，则创建过一次就创建不了了

	ItemPopUp = CreateWidget<UInv_ItemPopUp>(this, ItemPopUpClass);
	GridSlots[GridIndex]->SetItemPopUp(ItemPopUp);  // GridSlot.h中指向ItemPopUp的若指针就是为了防止重复创建的

	OwningCanvasPanel->AddChild(ItemPopUp);  // 将ItemPopUp添加到Inventory Menu中
	// 设置弹出菜单的位置和大小
	UCanvasPanelSlot* CanvasSlot = UWidgetLayoutLibrary::SlotAsCanvasSlot(ItemPopUp);
	const FVector2D MousePosition = UWidgetLayoutLibrary::GetMousePositionOnViewport(GetOwningPlayer());
	CanvasSlot->SetPosition(MousePosition - ItemPopUpOffset);
	CanvasSlot->SetSize(ItemPopUp->GetBoxSize());

	// 绑定button事件
	const int32 SliderMax = GridSlots[GridIndex]->GetStackCount() - 1;
	if (RightClickedItem->IsStackable() && SliderMax > 0)
	{
		ItemPopUp->OnSplit.BindDynamic(this, &ThisClass::OnPopUpMenuSplit);      // 如果item可分割的，绑定OnSplit回调。否则不用绑
		ItemPopUp->SetSliderParams(SliderMax, FMath::Max(1, GridSlots[GridIndex]->GetStackCount() / 2));
	}
	else
	{
		// ItemPopUp->CollapseSplitButton();
		ItemPopUp->DisableSplitButton();
	}
	
	ItemPopUp->OnDrop.BindDynamic(this, &ThisClass::OnPopUpMenuDrop);  // 绑定OnDrop事件
	
	if (RightClickedItem->IsConsumable())
	{
		ItemPopUp->OnConsume.BindDynamic(this, &ThisClass::OnPopUpMenuConsume);
	}
	else
	{
		ItemPopUp->CollapseConsumeButton();
	}
}


void UInv_InventoryGrid::AddItem(UInv_InventoryItem* Item)
{
	if (!MatchesCategory(Item)) return;  // 检查物品类别是否匹配

	FInv_SlotAvailabilityResult Result = HasRoomForItem(Item);  // 为了得到槽位可用性结果
	AddItemToIndices(Result, Item);
}

// 清除悬停的物品
void UInv_InventoryGrid::ClearHoverItem()
{
	if (!IsValid(HoverItem)) return;

	HoverItem->SetInventoryItem(nullptr);
	HoverItem->SetIsStackable(false);
	HoverItem->SetPreviousGridIndex(INDEX_NONE);
	HoverItem->UpdateStackCount(0);
	HoverItem->SetImageBrush(FSlateNoResource());

	HoverItem->RemoveFromParent();
	HoverItem = nullptr;

	ShowCursor();
}

void UInv_InventoryGrid::ShowCursor()
{
	if (!IsValid(GetOwningPlayer())) return;
	GetOwningPlayer()->SetMouseCursorWidget(EMouseCursor::Default, GetVisibleCursorWidget());
}

void UInv_InventoryGrid::HideCursor()
{
	if (!IsValid(GetOwningPlayer())) return;
	GetOwningPlayer()->SetMouseCursorWidget(EMouseCursor::Default, GetHiddenCursorWidget());
}

void UInv_InventoryGrid::SetOwningCanvas(UCanvasPanel* OwningCanvas)
{
	OwningCanvasPanel = OwningCanvas;
}

bool UInv_InventoryGrid::HasHoverItem()
{
	return IsValid(HoverItem);
}

UInv_HoverItem* UInv_InventoryGrid::GetHoverItem() const
{
	return HoverItem;
}

void UInv_InventoryGrid::AddItemToIndices(const FInv_SlotAvailabilityResult& Result, UInv_InventoryItem* NewItem)
{
	for (const auto& Availability : Result.SlotAvailabilities)  // 对于Item可用性Result中每个可用槽位
	{
		AddItemAtIndex(NewItem, Availability.Index, Result.bStackable, Availability.AmountToFill);  // 将ItemWidget添加到Canvas
		UpdateGridSlots(NewItem, Availability.Index, Result.bStackable, Availability.AmountToFill);  // 更新小格子属性
	}
	
}

void UInv_InventoryGrid::AddItemAtIndex(UInv_InventoryItem* Item, const int32 Index, const bool bStackable, const int32 StackAmount)
{
	// 获得Item的Grid Fragment和Image Fragment
	const FInv_GridFragment* GridFragment = GetFragment<FInv_GridFragment>(Item, FragmentTags::GridFragment);
	const FInv_ImageFragment* ImageFragment = GetFragment<FInv_ImageFragment>(Item, FragmentTags::IconFragment);
	if (!GridFragment || !ImageFragment) return;

	// 创建一个新的SlottedItem widget
	UInv_SlottedItem* SlottedItem = CreateWidget<UInv_SlottedItem>(GetOwningPlayer(), SlottedItemClass);
	SlottedItem->SetInventoryItem(Item);
	SetSlottedItemImage(SlottedItem, GridFragment, ImageFragment);
	SlottedItem->SetGridIndex(Index);
	SlottedItem->SetIsStackable(bStackable);
	SlottedItem->UpdateStackCount(bStackable? StackAmount:0);
	SlottedItem->OnSlottedItemClicked.AddDynamic(this, &ThisClass::OnSlottedItemClicked); // 在创建一个Item Widget时，绑定点击事件
	
	// 添加到Canvas
	AddSlottedItemToCanvas(Index, GridFragment, SlottedItem);
	
	// 把控件存到TMap中
	SlottedItems.Add(Index, SlottedItem);
}

void UInv_InventoryGrid::AddSlottedItemToCanvas(const int32 Index, const FInv_GridFragment* GridFragment, UInv_SlottedItem* SlottedItem) const
{
	CanvasPanel->AddChild(SlottedItem);
	UCanvasPanelSlot* CanvasSlot = UWidgetLayoutLibrary::SlotAsCanvasSlot(SlottedItem); // 用childwidget 获取小格子的画布Canvas Slot，布局
	CanvasSlot->SetSize(GetDrawSize(GridFragment));
	const FVector2D DrawPos = UInv_WidgetUtils::GetPositionFromIndex(Index, Columns) * TileSize;  // 获取小格子位置
	const FVector2D DrawPosWithPadding = DrawPos + FVector2D(GridFragment->GetGridPadding());
	CanvasSlot->SetPosition(DrawPosWithPadding);
}


void UInv_InventoryGrid::UpdateGridSlots(UInv_InventoryItem* NewItem, const int32 Index, bool bStackableItem, const int32 StackAmount)
{
	check(GridSlots.IsValidIndex(Index));

	if (bStackableItem)
	{
		GridSlots[Index]->SetStackCount(StackAmount); // 起始Index，也就是左上角的Index，为左上角的格子设置堆叠数
	}

	const FInv_GridFragment* GridFragment = GetFragment<FInv_GridFragment>(NewItem, FragmentTags::GridFragment);  // 获取Item的Grid Fragment
	const FIntPoint Dimensions = GridFragment ? GridFragment->GetGridSize() : FIntPoint(1, 1);

	//对Item二维的格子进行遍历
	UInv_InventoryStatics::ForEach2D(GridSlots, Index, Dimensions, Columns, [&](UInv_GridSlot* GridSlot)
	{
		GridSlot->SetInventoryItem(NewItem);
		GridSlot->SetUpperLeftIndex(Index);       // 为每个格子设置左上角格子索引，每个格子都从左上角格子读堆叠数
		GridSlot->SetOccupiedTexture();          //  设置格子为占用状态（背景图片变色）
		GridSlot->SetAvailable(false);
	});
}


FVector2D UInv_InventoryGrid::GetDrawSize(const FInv_GridFragment* GridFragment) const
{
	const float IconTileWidth = TileSize - GridFragment->GetGridPadding() * 2;
	FVector2D IconSize = GridFragment->GetGridSize() * IconTileWidth;
	return IconSize;
}

void UInv_InventoryGrid::SetSlottedItemImage(const UInv_SlottedItem* SlottedItem, const FInv_GridFragment* GridFragment, const FInv_ImageFragment* ImageFragment) const
{
	FSlateBrush Brush;
	Brush.SetResourceObject(ImageFragment->GetIcon());
	Brush.DrawAs = ESlateBrushDrawType::Image;
	Brush.ImageSize = GetDrawSize(GridFragment);
	SlottedItem->SetImageBrush(Brush);
}


void UInv_InventoryGrid::ConstructGrid()
{
	GridSlots.Reserve(Rows*Columns); // 预分配内存以提高性能
	for (int32 Row = 0; Row < Rows; ++Row)
	{
		for (int32 Col = 0; Col < Columns; ++Col)
		{
			UInv_GridSlot* NewSlot = CreateWidget<UInv_GridSlot>(this, GridSlotClass); // 一个新的小格子widget
			CanvasPanel->AddChild(NewSlot);

			const FIntPoint TilePosition(Col, Row); // 小格子的行列位置
			int32 Index = UInv_WidgetUtils::GetIndexFromPosition(TilePosition, Columns); // 根据位置计算索引
			NewSlot->SetTileIndex(Index); // 设置索引

			UCanvasPanelSlot* CanvasSlot = UWidgetLayoutLibrary::SlotAsCanvasSlot(NewSlot); // 用childwidget 获取小格子的Canvas Slot，布局
			CanvasSlot->SetSize(FVector2D(TileSize));
			CanvasSlot->SetPosition(FVector2D(TilePosition) * TileSize); // 设置canvas slot位置

			GridSlots.Add(NewSlot); // 添加到网格小格子数组中

			// 绑定回调
			NewSlot->GridSlotClicked.AddDynamic(this, &ThisClass::OnGridSlotClicked);
			NewSlot->GridSlotHovered.AddDynamic(this, &ThisClass::OnGridSlotHovered);
			NewSlot->GridSlotUnhovered.AddDynamic(this, &ThisClass::OnGridSlotUnhovered);
		}
	}
}

void UInv_InventoryGrid::OnGridSlotClicked(int32 GridIndex, const FPointerEvent& MouseEvent)
{
	if (!IsValid(HoverItem)) return;   // 如果无HoverItem，直接返回
	if (!GridSlots.IsValidIndex(ItemDropIndex)) return;   // HoverItem的左上角格子

	if (CurrentQueryResult.ValidItem.IsValid() && GridSlots.IsValidIndex(CurrentQueryResult.UpperLeftIndex))   // 挡路物品的左上角格子
	{
		OnSlottedItemClicked(CurrentQueryResult.UpperLeftIndex, MouseEvent);   // 如果挡路物品存在，交换或者堆叠
		return;
	}

	// 如果没有挡路物品，就把HoverItem放到鼠标所在的格子上
	if (!IsInGridBounds(ItemDropIndex, HoverItem->GetGridDimensions())) return;
	auto GridSlot = GridSlots[ItemDropIndex];
	if (!GridSlot->GetInventoryItem().IsValid())
	{
		PutDownOnIndex(ItemDropIndex);  // 放下物品(创建item widget，更新grid slot状态)
	}
}

void UInv_InventoryGrid::PutDownOnIndex(const int32 Index)
{
	if (!IsValid(HoverItem)) return; 
	AddItemAtIndex(HoverItem->GetInventoryItem(), Index, HoverItem->IsStackable(), HoverItem->GetStackCount());  // 创建新slotted item widget，添加到CanvasPanel
	UpdateGridSlots(HoverItem->GetInventoryItem(), Index, HoverItem->IsStackable(), HoverItem->GetStackCount());  // 更新 gridslots 的状态
	ClearHoverItem();
}

UUserWidget* UInv_InventoryGrid::GetVisibleCursorWidget()
{
	if (!IsValid(GetOwningPlayer())) return nullptr;
	if (!IsValid(VisibleCursorWidget))
	{
		VisibleCursorWidget = CreateWidget<UUserWidget>(GetOwningPlayer(), VisibleCursorWidgetClass);
	}
	return VisibleCursorWidget;
}

UUserWidget* UInv_InventoryGrid::GetHiddenCursorWidget()
{
	if (!IsValid(GetOwningPlayer())) return nullptr;
	if (!IsValid(HiddenCursorWidget))
	{
		HiddenCursorWidget = CreateWidget<UUserWidget>(GetOwningPlayer(), HiddenCursorWidgetClass);
	}
	return HiddenCursorWidget;
}

bool UInv_InventoryGrid::IsSameStackable(const UInv_InventoryItem* ClickedInventoryItem) const
{
	const bool bIsSameItem = ClickedInventoryItem == HoverItem->GetInventoryItem();  
	const bool bIsStackable = ClickedInventoryItem->IsStackable();  
	return bIsSameItem && bIsStackable && HoverItem->GetItemTag().MatchesTagExact(ClickedInventoryItem->GetItemManifest().GetItemTag());
}

// 如果是带着HoverItem的，返回
void UInv_InventoryGrid::OnGridSlotHovered(int32 GridIndex, const FPointerEvent& MouseEvent)
{
	if (IsValid(HoverItem)) return;

	UInv_GridSlot* GridSlot = GridSlots[GridIndex];
	if (GridSlot->IsAvailable())     // 悬停时如果格子是空的
	{
		GridSlot->SetOccupiedTexture();
	}
}

void UInv_InventoryGrid::OnGridSlotUnhovered(int32 GridIndex, const FPointerEvent& MouseEvent)
{
	if (IsValid(HoverItem)) return;

	UInv_GridSlot* GridSlot = GridSlots[GridIndex];
	if (GridSlot->IsAvailable())    // 离开时如果格子是空的
	{
		GridSlot->SetUnoccupiedTexture();
	}
}

// 点击分割按钮，分割物品堆叠，更新SlottedItems的堆叠数（原来的item），创建新的Hover item
void UInv_InventoryGrid::OnPopUpMenuSplit(int32 SplitAmount, int32 Index)
{
	UInv_InventoryItem* RightClickedItem = GridSlots[Index]->GetInventoryItem().Get();
	if (!IsValid(RightClickedItem)) return;
	if (!RightClickedItem->IsStackable()) return;

	const int32 UpperLeftIndex = GridSlots[Index]->GetUpperLeftIndex();
	UInv_GridSlot* UpperLeftGridSlot = GridSlots[UpperLeftIndex];
	const int32 StackCount = UpperLeftGridSlot->GetStackCount();
	const int32 NewStackCount = StackCount - SplitAmount;

	UpperLeftGridSlot->SetStackCount(NewStackCount);
	SlottedItems.FindChecked(UpperLeftIndex)->UpdateStackCount(NewStackCount);

	AssignHoverItem(RightClickedItem, UpperLeftIndex, UpperLeftIndex);
	HoverItem->UpdateStackCount(SplitAmount);
}

// 先拿到鼠标上，再移除
void UInv_InventoryGrid::OnPopUpMenuDrop(int32 Index)
{
	UInv_InventoryItem* RightClickedItem = GridSlots[Index]->GetInventoryItem().Get();
	if (!IsValid(RightClickedItem)) return;
	
	AssignHoverItem(RightClickedItem, Index, Index);  // 拿到鼠标上
	RemoveItemFromGrid(RightClickedItem, Index);  // 清空格子
	DropItem();   
}

// 服务器端丢弃物品，清除HoverItem
void UInv_InventoryGrid::DropItem()
{
	if (!IsValid(HoverItem)) return;
	if (!IsValid(HoverItem->GetInventoryItem())) return;

	InventoryComponent->Server_DropItem(HoverItem->GetInventoryItem(), HoverItem->GetStackCount());  // 通知服务器端丢弃物品

	ClearHoverItem();
	ShowCursor();
}

// 消耗物品，更新堆叠数，通知服务器
void UInv_InventoryGrid::OnPopUpMenuConsume(int32 Index)
{
	UInv_InventoryItem* RightClickedItem = GridSlots[Index]->GetInventoryItem().Get();
	if (!IsValid(RightClickedItem)) return;
	
	const int32 UpperLeftIndex = GridSlots[Index]->GetUpperLeftIndex();
	UInv_GridSlot* UpperLeftGridSlot = GridSlots[UpperLeftIndex];
	const int32 NewStackCount = UpperLeftGridSlot->GetStackCount() - 1;
	
	UpperLeftGridSlot->SetStackCount(NewStackCount);
	SlottedItems.FindChecked(UpperLeftIndex)->UpdateStackCount(NewStackCount);
	
	InventoryComponent->Server_ConsumeItem(RightClickedItem);    // 通知服务器端消耗物品，更新stack数量，OnConsume这个操作一定要在服务器上执行
	
	if (NewStackCount <= 0)
	{
		RemoveItemFromGrid(RightClickedItem, Index);
	}
}

bool UInv_InventoryGrid::MatchesCategory(const UInv_InventoryItem* Item) const
{
	return Item->GetItemManifest().GetItemCategory() == ItemCategory;
}

