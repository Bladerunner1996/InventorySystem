// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Inv_Highlightable.h"
#include "Components/StaticMeshComponent.h"
#include "Inv_HighlightableStaticMesh.generated.h"

/**
 *  就是一个可以控制自己高亮的静态网格组件，继承自static mesh component 和 Highlightable的interface，
 *  可以通过 UActorComponent* Highlightable = LastActor->FindComponentByInterface(UInv_Highlightable::StaticClass()) 找到这个组件，来确认是不是可以高亮的物体
 */
UCLASS()
class INVENTORY_API UInv_HighlightableStaticMesh : public UStaticMeshComponent, public IInv_Highlightable
{
	GENERATED_BODY()
public:
	virtual void Highlight_Implementation() override;
	virtual void UnHighlight_Implementation() override;

private:

	UPROPERTY(EditAnywhere, Category="Inventory")
	TObjectPtr<UMaterialInterface> HighlightMaterial; // 高亮材质
};
