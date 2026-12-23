# 2026-12-23: a crash at the start with common.bpc: deleted buildings left in the world's lists

Reported: x64 Windows, `a1d5ba1`, an execute fault in `CStreaming::DeleteAllRwObjects` from the first script's LOAD_SCENE.
The minidump has a virtual call through an entity whose vtable is `CPlaceable`'s: destroyed, but still in a sector list.

**Cause**
`CEntity::Remove` works out the sectors again, from the model's bounds and `bIsBIGBuilding`. Three things changed them with
the instance in the lists, so it stayed there after `CIplStore::RemoveIpl` deleted it:
- `AddBuildingInstancesToWorld` makes an instance over 300 a big building; a binary IPL's is in the small sectors by then.
  PC's own are never over 300 there, a model common.bpc gives a longer distance is.
- It gives a LOD's model its child's collision, with other instances of that model in the lists. This one needs no archive.
- A `.col` name two models have: the first load and the later ones chose different models.

**Done**
- `TakeOutInstancesThatCanChange`: those instances leave the lists before the loop and go back after it.
- `LoadCollisionFileFirstTime` takes the lowest id of a name, which is the one `LoadCollisionFile` finds again.

**Tested**
- A harness on the x86-64 port (null renderer): SA's 1.0 data files, with binary IPLs, collisions and an archive made up at
  random. The first cause crashed in `DeleteAllRwObjects` before the change. After it, IPLs and collisions loaded and let
  go in turn leave no deleted instance in the lists: 70 seeds with an archive, 25 without, 4 with the game's map off.
- Not run: the game itself, the real common.bpc, a Windows build. Which of the three the report's crash was isn't known.

**Next**
- A LOD's model whose collision is deleted for its child's can have lent it to a third model, which keeps the pointer. The
  random links make that; whether the game's own do isn't checked for the binary IPLs.
