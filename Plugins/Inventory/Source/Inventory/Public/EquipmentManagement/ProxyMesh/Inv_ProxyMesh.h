// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Rendering/RenderCommandPipes.h"
#include "Inv_ProxyMesh.generated.h"

class UInv_EquipmentComponent;

// 这是一个代理网格类，用于在Inventory Menu中显示玩家控制的角色的装备网格。有一个弱指针指向玩家控制的角色的USkeletalMeshComponent，同时一个强指针指向Inventory Menu中的代理SkeletalMesh。
// 这个Actor自由地放置在场景中，通常是一个不可见的Actor，生命周期与PlayerController不同，很早就调用了自己的BeginPlay()。
// 通常的做法是，创建一些委托，在PlayerController拥有pawn时，再设置这个弱指针SourceMesh，但是这时PlayerController都没有初始化呢。
// 反过来，可以在PlayerController上，当playercontroller初始化时搜索到这个Actor，然后设置SourceMesh指针。但是PlayerController不应该直接依赖于这个Actor，不应该知道这个Actor的存在。
// 所以，这个Actor在BeginPlay()时会延迟初始化SourceMesh指针，直到PlayerController拥有一个有效的Pawn（也就是玩家控制的角色）为止。
// 在游戏开始的几帧会检查
UCLASS()
class INVENTORY_API AInv_ProxyMesh : public AActor
{
	GENERATED_BODY()

public:
	AInv_ProxyMesh();  //SetReplicates(false);
	USkeletalMeshComponent* GetMesh() const { return Mesh; }

protected:
	virtual void BeginPlay() override;

private:

	// 弱指针player-controlled Character.
	TWeakObjectPtr<USkeletalMeshComponent> SourceMesh;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UInv_EquipmentComponent> EquipmentComponent;

	// proxy mesh we will see in the Inventory Menu.
	UPROPERTY(VisibleAnywhere)
	TObjectPtr<USkeletalMeshComponent> Mesh;

	// 用于延迟初始化
	FTimerHandle TimerForNextTick;
	void DelayedInitializeOwner();
	void DelayedInitialization();
};
