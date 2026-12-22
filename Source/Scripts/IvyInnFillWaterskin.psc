;BEGIN FRAGMENT CODE - Do not edit anything between this and the end comment
;NEXT FRAGMENT INDEX 1
Scriptname IvyInnFillWaterskin Extends TopicInfo Hidden

;BEGIN FRAGMENT Fragment_0
Function Fragment_0(ObjectReference akSpeakerRef)
Actor akSpeaker = akSpeakerRef as Actor
;BEGIN CODE

    Actor player = Game.GetPlayer()

    FillBottles(player, IvyEmptyMeadBottle, IvyBottledWaterMead)
    FillBottles(player, IvyEmptyWineBottle, IvyBottledWaterWine)
    FillBottles(player, IvyEmptySujammaBottle, IvyBottledWaterSujamma)
    FillBottles(player, IvyEmptyBrandyBottle, IvyBottledWaterBrandy)
    FillBottles(player, IvyBottledWaterMeadDirty, IvyBottledWaterMead)
    FillBottles(player, IvyBottledWaterWineDirty, IvyBottledWaterWine)
    FillBottles(player, IvyBottledWaterSujammaDirty, IvyBottledWaterSujamma)
    FillBottles(player, IvyBottledWaterBrandyDirty, IvyBottledWaterBrandy)
    FillBottles(player, IvyBottledWaterMeadFoul, IvyBottledWaterMead)
    FillBottles(player, IvyBottledWaterWineFoul, IvyBottledWaterWine)
    FillBottles(player, IvyBottledWaterSujammaFoul, IvyBottledWaterSujamma)
    FillBottles(player, IvyBottledWaterBrandyFoul, IvyBottledWaterBrandy)

    FillWaterskins(player)

;END CODE
EndFunction
;END FRAGMENT

;END FRAGMENT CODE - Do not edit anything between this and the begin comment

MiscObject Property Gold001 Auto
GlobalVariable Property IvyCostGlobal Auto
Potion Property IvyWaterBottle01 Auto
Potion Property IvyWaterBottle Auto
Potion Property IvyWaterBottle02 Auto
Potion Property IvyWaterBottle03 Auto
Potion Property IvyWaterskinDirty01 Auto
Potion Property IvyWaterskinDirty02 Auto
Potion Property IvyWaterskinDirty03 Auto
Potion Property IvyWaterskinFoul01 Auto
Potion Property IvyWaterskinFoul02 Auto
Potion Property IvyWaterskinFoul03 Auto
Potion Property IvyEmptyMeadBottle Auto
Potion Property IvyEmptyWineBottle Auto
Potion Property IvyEmptySujammaBottle Auto
Potion Property IvyEmptyBrandyBottle Auto
Potion Property IvyBottledWaterMead Auto
Potion Property IvyBottledWaterWine Auto
Potion Property IvyBottledWaterSujamma Auto
Potion Property IvyBottledWaterBrandy Auto
Potion Property IvyBottledWaterMeadDirty Auto
Potion Property IvyBottledWaterWineDirty Auto
Potion Property IvyBottledWaterSujammaDirty Auto
Potion Property IvyBottledWaterBrandyDirty Auto
Potion Property IvyBottledWaterMeadFoul Auto
Potion Property IvyBottledWaterWineFoul Auto
Potion Property IvyBottledWaterSujammaFoul Auto
Potion Property IvyBottledWaterBrandyFoul Auto

Function FillBottles(Actor player, Potion emptyBottle, Potion filledBottle)
    if !emptyBottle || !filledBottle
        return
    endif

    int count = player.GetItemCount(emptyBottle)
    if count > 0
        player.RemoveItem(emptyBottle, count)
        player.AddItem(filledBottle, count)
    endif
EndFunction

Function FillWaterskins(Actor player)
    if !IvyWaterBottle01 || !IvyWaterBottle || !IvyWaterBottle02 || !IvyWaterBottle03
        return
    endif

    int total = TakeAll(player, IvyWaterBottle)
    total += TakeAll(player, IvyWaterBottle02)
    total += TakeAll(player, IvyWaterBottle03)
    total += TakeAll(player, IvyWaterskinDirty01)
    total += TakeAll(player, IvyWaterskinDirty02)
    total += TakeAll(player, IvyWaterskinDirty03)
    total += TakeAll(player, IvyWaterskinFoul01)
    total += TakeAll(player, IvyWaterskinFoul02)
    total += TakeAll(player, IvyWaterskinFoul03)

    if total <= 0
        return
    endif

    player.AddItem(IvyWaterBottle01, total)

    int iAmount = IvyCostGlobal.GetValue() as int
    player.RemoveItem(Gold001, iAmount)
EndFunction

int Function TakeAll(Actor player, Potion item)
    if !item
        return 0
    endif

    int count = player.GetItemCount(item)
    if count > 0
        player.RemoveItem(item, count)
    endif
    return count
EndFunction
