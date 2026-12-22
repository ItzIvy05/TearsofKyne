Scriptname IvyFillWaterEffect extends ActiveMagicEffect

Event OnEffectStart(Actor akTarget, Actor akCaster)
    akCaster.SendModEvent("TOK_FillWater")
EndEvent