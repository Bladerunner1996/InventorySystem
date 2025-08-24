#pragma once

#include "CoreMinimal.h"
#include "Net/Serialization/FastArraySerializer.h"   // 还要向 Inventory.Build.cs 添加 "NetCore" 模块依赖

#include "Inv_FastArray.generated.h"

/*
 * 四个步骤来创建一个FastArraySerializer：
 * 1. 创建一个继承自FFastArraySerializerItem的结构体。一个单一条目在FastArray中
 * 2. 创建一个继承自FFastArraySerializer的结构体。这个结构体包含一个TArray<FInv_InventoryEntry> Entries; 属性
 * 3. 实现NetDeltaSerialize函数。这个函数会被FastArrayDeltaSerialize调用
 * 4. 特化TStructOpsTypeTraits 。告诉反射系统这个结构体是一个FastArraySerializer
 * 
 * 拾取物品的时候，不希望将一个实际的actor存起来，而是一个自定义的UObject
 */

class UInv_ItemComponent;
class UInv_InventoryComponent;
class UInv_InventoryItem;
struct FGameplayTag;

// 1.创建一个继承自FFastArraySerializerItem的结构体。一个单一条目在FastArray中
USTRUCT(BlueprintType)
struct FInv_InventoryEntry : public FFastArraySerializerItem
{
	GENERATED_BODY()

	FInv_InventoryEntry() {}

private:
	friend struct FInv_InventoryFastArray;  // 让FInv_InventoryFastArray可以访问本类的私有成员
	friend UInv_InventoryComponent;

	UPROPERTY()
	TObjectPtr<UInv_InventoryItem> Item = nullptr;   // 我们自己创建的用于存储信息的 UObject
	
};

// 2.创建一个继承自FFastArraySerializer的结构体。
USTRUCT(BlueprintType)
struct FInv_InventoryFastArray : public FFastArraySerializer
{
	GENERATED_BODY()

	FInv_InventoryFastArray() : OwnerComponent(nullptr) {}
	FInv_InventoryFastArray(UActorComponent* InOwnerComponent) : OwnerComponent(InOwnerComponent) {}

	TArray<UInv_InventoryItem*> GetAllItems() const; // 一个getter。获取所有条目中的items

	// FFastArraySerializer的重载函数。非必要
		// 注意：这些函数不是虚函数，而是通过模板代码调用的
			// 可以在Removal之前访问要删除的条目，可以用于广播委托
	void PreReplicatedRemove(const TArrayView<int32> RemovedIndices, int32 FinalSize);   // NOTE: intentionally not virtual; invoked via templated code, // @see FInv_InventoryEntry
			// 可以在添加之后访问要添加的条目
	void PostReplicatedAdd(const TArrayView<int32> AddedIndices, int32 FinalSize);   
	// End FFastArraySerializer的重载函数

	// 3. NetDeltaSerialize函数
	bool NetDeltaSerialize(FNetDeltaSerializeInfo& DeltaParams)
	{
		return FastArrayDeltaSerialize<FInv_InventoryEntry, FInv_InventoryFastArray>(Entries, DeltaParams, *this);
	}

	// 添加和删除条目的函数
	UInv_InventoryItem* AddEntry(UInv_ItemComponent* ItemComponent);   // 通过ItemComponent添加条目，需要先用ItemComponent获取Manifest，再创建一个UInv_InventoryItem
	UInv_InventoryItem* AddEntry(UInv_InventoryItem* Item);  // 直接通过UInv_InventoryItem添加条目
	void RemoveEntry(UInv_InventoryItem* Item);

	UInv_InventoryItem* FindFirstItemByTag(const FGameplayTag& ItemTag);   // 查找第一个指定Tag的条目
	
	
private:
	friend UInv_InventoryComponent;
	
	UPROPERTY()
	TArray<FInv_InventoryEntry> Entries;   // 实际存储条目的数组
	
	UPROPERTY(NotReplicated)   // 我们不想让拥有者component的引用被复制，在这里就是InventoryComponent。加上此宏，这个属性不会被复制。
	TObjectPtr<UActorComponent> OwnerComponent;
	
};

// 4. 特化TStructOpsTypeTraits 。告诉反射系统这个结构体是一个FastArraySerializer

template<>
struct TStructOpsTypeTraits<FInv_InventoryFastArray> : public TStructOpsTypeTraitsBase2<FInv_InventoryFastArray>
{
	enum
	{
		WithNetDeltaSerializer = true,   // 这个结构体支持NetDeltaSerialize
	};
};
