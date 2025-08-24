#include "Items/Manifest/Inv_ItemManifest.h"

#include "Items/Inv_InventoryItem.h"
#include "Items/Components/Inv_ItemComponent.h"
#include "Items/Fragments/Inv_ItemFragment.h"
#include "Widgets/Composite/Inv_CompositeBase.h"

//创建一个InventoryItem实例，并用当前的Manifest数据进行初始化
UInv_InventoryItem* FInv_ItemManifest::Manifest(UObject* NewOuter)
{
	UInv_InventoryItem* Item = NewObject<UInv_InventoryItem>(NewOuter, UInv_InventoryItem::StaticClass());
	Item->SetItemManifest(*this);  // 设置当前新建的Item的Manifest数据
	for (auto& Fragment : Fragments)
	{
		Fragment.GetMutable<FInv_ItemFragment>().Manifest();  // 调用每个Fragment的Manifest函数
	}
	ClearFragments(); // 为什么要清除Fragments数组？ 因为Manifest函数调用后，Fragments中的数据已经被应用到Item中了，清除可以释放内存
	return Item;
}

// 将Manifest中的所有InventoryItemFragment应用到Composite上
void FInv_ItemManifest::AssimilateInventoryFragments(UInv_CompositeBase* Composite) const
{
	const auto& InventoryItemFragments = GetAllFragmentsOfType<FInv_InventoryItemFragment>();  // 所有继承自 InventoryItemFragment 的 Fragments
	for (const auto& Fragment : InventoryItemFragments)
	{
		// lambda函数要符合 UInv_CompositeBase的ApplyFunction签名，这里是对Composite的所有（继承自 composite base的）子类都调用了 apply function。
		// 这里捕获Fragment by value因为是指针，大小无所谓。
		Composite->ApplyFunction([Fragment](UInv_CompositeBase* Widget) 
		{
			Fragment->Assimilate(Widget);
		});
	}
}

void FInv_ItemManifest::SpawnPickupActor(const UObject* WorldContextObject, const FVector& SpawnLocation, const FRotator& SpawnRotation)
{
	if (!IsValid(PickupActorClass) || !IsValid(WorldContextObject)) return;

	AActor* SpawnedActor = WorldContextObject->GetWorld()->SpawnActor<AActor>(PickupActorClass, SpawnLocation, SpawnRotation);  // 在指定位置和旋转生成一个拾取物品的Actor
	if (!IsValid(SpawnedActor)) return;

	// 生成的actor应该有一个Item Component。 Set the item manifest, item category, item type, etc.
	UInv_ItemComponent* ItemComp = SpawnedActor->FindComponentByClass<UInv_ItemComponent>();
	check(ItemComp);

	ItemComp->InitItemManifest(*this); //
}

// 清除Fragments数组，释放内存
void FInv_ItemManifest::ClearFragments()
{
	for (auto& Fragment : Fragments)
	{
		Fragment.Reset();
	}
	Fragments.Empty();
}
