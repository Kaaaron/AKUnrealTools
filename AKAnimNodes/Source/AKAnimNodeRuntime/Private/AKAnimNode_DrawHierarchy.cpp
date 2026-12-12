// Copyright 2026 Aaron Kemner, All Rights reserved.


#include "AKAnimNode_DrawHierarchy.h"

#include "HAL/IConsoleManager.h"
#include "BoneContainer.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(AKAnimNode_DrawHierarchy)

#if ENABLE_ANIM_DEBUG
static TAutoConsoleVariable<bool> CVarEnableDrawHierarchyAnimNode(
TEXT("a.AnimNode.DrawHierarchy"),
	true,
	TEXT("Enables debug drawing via DrawHierarchy AKAnimNodes."));
#endif

void FAKAnimNode_DrawHierarchy::GatherDebugData(FNodeDebugData& DebugData)
{
	DECLARE_SCOPE_HIERARCHICAL_COUNTER_ANIMNODE(GatherDebugData)
	DebugData.AddDebugItem(DebugData.GetNodeName(this));
	
	ComponentPose.GatherDebugData(DebugData);
}

#if ENABLE_ANIM_DEBUG
void FAKAnimNode_DrawHierarchy::InitializeBoneReferences(const FBoneContainer& RequiredBones)
{
	DECLARE_SCOPE_HIERARCHICAL_COUNTER_ANIMNODE(InitializeBoneReferences)
	
	if (Mode == EAKDrawHierarchyMode::WholeHierarchy)
		{ return; }
	
	if(!StartBone.Initialize(RequiredBones))
	{
#if WITH_EDITOR
		AddValidationVisualWarning(FText::FromString(FString::Printf(TEXT("Invalid StartBone %s"), 
			*StartBone.BoneName.ToString())));
#endif
	}
}

bool FAKAnimNode_DrawHierarchy::IsValidToEvaluate(const USkeleton* Skeleton, const FBoneContainer& RequiredBones)
{
	DECLARE_SCOPE_HIERARCHICAL_COUNTER_ANIMNODE(IsValidToEvaluate)
	
	if (Mode == EAKDrawHierarchyMode::WholeHierarchy)
		{ return RequiredBones.GetNumBones() > 0; }
	
	return StartBone.IsValidToEvaluate(RequiredBones);
}

void FAKAnimNode_DrawHierarchy::EvaluateSkeletalControl_AnyThread(FComponentSpacePoseContext& Output,
                                                                  TArray<FBoneTransform>& OutBoneTransforms)
{
	DECLARE_SCOPE_HIERARCHICAL_COUNTER_ANIMNODE(EvaluateSkeletalControl_AnyThread)
	
	if (!Output.AnimInstanceProxy)
	{
		return;
	}
	
	FAnimInstanceProxy& DrawProxy = *Output.AnimInstanceProxy;
	const FBoneContainer& RequiredBones = Output.AnimInstanceProxy->GetRequiredBones();
	
	if (!(bRequestDraw || CVarEnableDrawHierarchyAnimNode.GetValueOnAnyThread()))
	{
		return;
	}
	bRequestDraw = false;
	
	auto DrawBoneIndex = [&](const FCompactPoseBoneIndex& Bone, const FBoneContainer& Hierarchy) -> void
	{
		const FTransform Transform = Output.Pose.GetComponentSpaceTransform(Bone) * DrawProxy.GetComponentTransform();
		switch (Style)
		{
			case EAKDrawHierarchyStyle::Axes:
				DrawProxy.AnimDrawDebugCoordinateSystem(Transform.GetLocation(), Transform.Rotator(), Size, 
					false, -1.f, 1.f, SDPG_Foreground);
				break;
			case EAKDrawHierarchyStyle::Points:
				DrawProxy.AnimDrawDebugPoint(Transform.GetLocation(), Size, Color, 
					false, -1.f, SDPG_Foreground);
				break;
			case EAKDrawHierarchyStyle::Lines:
				const FCompactPoseBoneIndex ParentIdx = RequiredBones.GetParentBoneIndex(Bone);
				if (!ParentIdx.IsValid())
				{ break; }
				const FTransform Parent = Output.Pose.GetComponentSpaceTransform(ParentIdx)  * DrawProxy.GetComponentTransform();
				DrawProxy.AnimDrawDebugLine(Transform.GetLocation(), Parent.GetLocation(), Color, 
					false, -1.f, Size, SDPG_Foreground);
		}
	};
	
	if (Mode == EAKDrawHierarchyMode::WholeHierarchy)
	{
		for (const FCompactPoseBoneIndex Idx : RequiredBones.ForEachCompactPoseBoneIndex())
		{
			DrawBoneIndex(Idx, RequiredBones);
		}
		return;
	}

	const int CurrentDepth = FMath::Max(Depth, 1);
	const FCompactPoseBoneIndex StartBoneIdx = StartBone.GetCompactPoseIndex(RequiredBones);
	
	auto DrawParents = [&]()->void
	{
		int Running = CurrentDepth;
		FCompactPoseBoneIndex ParentIdx = StartBoneIdx;
		while (Running > 0 
			&& ParentIdx.IsValid())
		{
			DrawBoneIndex(ParentIdx, RequiredBones);
			ParentIdx = RequiredBones.GetParentBoneIndex(ParentIdx);
			Running--;
		}
	};
	
	auto DrawChildren = [&]()->void
	{
		for (const FCompactPoseBoneIndex Idx : RequiredBones.ForEachCompactPoseBoneIndex())
		{
			int DepthToParent = 0;
			FCompactPoseBoneIndex ChildIdx = Idx;
			while (DepthToParent < CurrentDepth 
				&& ChildIdx.IsValid())
			{
				if (StartBoneIdx == ChildIdx)
				{
					DrawBoneIndex(Idx, RequiredBones);
					break;
				}
				ChildIdx = RequiredBones.GetParentBoneIndex(ChildIdx);
				DepthToParent++;
			}
		}
	};
	
	switch (Mode)
	{
		case EAKDrawHierarchyMode::ParentsAndChildren:
			DrawParents();
			DrawChildren();
			return;
		case EAKDrawHierarchyMode::OnlyParents:
			DrawParents();
			return;
		case EAKDrawHierarchyMode::OnlyChildren:
			DrawChildren();
			return;
		default:
			checkNoEntry()
	}
}
#endif
