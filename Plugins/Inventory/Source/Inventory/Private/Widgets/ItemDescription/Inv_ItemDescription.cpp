// Fill out your copyright notice in the Description page of Project Settings.


#include "Widgets/ItemDescription/Inv_ItemDescription.h"

#include "Components/SizeBox.h"

FVector2D UInv_ItemDescription::GetBoxSize() const
{
	return SizeBox->GetDesiredSize();
}


// // 对所有子控件调用Collapse()，然后再调用父类的SetVisibility
// void UInv_ItemDescription::SetVisibility(ESlateVisibility InVisibility)
// {
// 	for (auto Child : GetChildren())
// 	{
// 		Child->Collapse();
// 	}
// 	Super::SetVisibility(InVisibility);
// }
