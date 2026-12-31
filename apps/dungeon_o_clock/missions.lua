-- Surface missions: a deterministic giver, a chest placed in the plan and the key handed over in dialogue.

local kItems = require('items')
local kDiary = require('diary')
local kKin = require('kin')

local M = {}

-- The first walkable kind of script.zones for each room that can hold a giver.
local kGivers = {
  forest = 'farmer', forest_deep = 'farmer', village = 'farmer', farm = 'farmer', forest_stable = 'farmer',
  garden = 'gardener', castle_garden = 'gardener',
  abbey_garden = 'monk', abbey_scriptorium = 'monk', abbey_refectory = 'monk',
  abbey_kitchen = 'monk', abbey_dorm = 'monk', abbey_church = 'monk',
  tavern = 'tavern_keeper', castle_chapel = 'monk',
  castle_chamber = 'nobleman', castle_treasury = 'merchant',
}

local kRewards = {
  { kind = 'coins', min = 12, max = 24 },
  { kind = 'item', id = 'potion' },
  { kind = 'item', id = 'scroll' },
  { kind = 'item', id = 'hourglass' },
  { kind = 'item', id = 'jewel' },
}

-- **The stories of the missions**: each giver kind has its own little tales, drawn from the new item sprites.
-- A story asks for one item before the key (`needs_item`, consumed when the key changes hands), names the key
-- sprite and gives the chest's reward. The text is short because it rides in the reply of the mission option.
local kStories = {
  farmer = {
    {
      id = 'field_bell', title = 'The Field Bell', needs_item = 'bell_hand',
      key_sprite = 'item_key_iron', key_label = 'Chest key',
      ask = 'Something is eating the wheat at night. A hand bell would warn the field.',
      give = 'Ring it if the rats come back.',
      open = 'The field chest yields its harvest.',
      reward = { kind = 'item', id = 'wheat_sheaf' },
    },
    {
      id = 'dry_seed', title = 'The Dry Seed', needs_item = 'seed_pouch',
      key_sprite = 'item_key_chest', key_label = 'Chest key',
      ask = 'The west field wants sowing before the rain. Bring a dry seed pouch.',
      give = 'Sow it by the well when the frost lifts.',
      open = 'The seed chest smells of dry earth.',
      reward = { kind = 'item', id = 'salve' },
    },
    {
      id = 'old_scarecrow', title = 'The Old Scarecrow', needs_item = 'rope_coil',
      key_sprite = 'item_key_rusty', key_label = 'Chest key',
      ask = 'The scarecrow lost its post. Bring a coil of rope to tie it again.',
      give = 'At dusk the crows go quiet and the field stirs.',
      open = 'The scarecrow\'s purse was hidden in the chest.',
      reward = { kind = 'coins', min = 14, max = 22 },
    },
    {
      id = 'well_bucket', title = 'The Well Bucket', needs_item = 'bucket',
      key_sprite = 'item_key_iron', key_label = 'Iron key',
      ask = 'The bucket went down the well with the rope. Bring another and the cattle drink.',
      give = 'Draw it at Lauds, when the water is cold.',
      open = 'A flask of tonic was tied under the lid.',
      reward = { kind = 'item', id = 'tonic' },
    },
    {
      id = 'barley_tithe', title = 'The Barley Tithe', needs_item = 'barley_sack',
      key_sprite = 'item_key_chest', key_label = 'Chest key',
      ask = 'The abbey asks its tithe and my cart has lost a wheel. Bring the barley and I will pay.',
      give = 'The tithe is paid and the barn keeps the rest.',
      open = 'The tithe chest held a handful of coins.',
      reward = { kind = 'coins', min = 16, max = 26 },
    },
    {
      id = 'damp_tinderbox', title = 'The Damp Tinderbox', needs_item = 'tinderbox',
      key_sprite = 'item_key_rusty', key_label = 'Rusty key',
      ask = 'The hearth will not catch and it has rained since Prime. Bring a dry tinderbox.',
      give = 'Dry tinder, and the fire takes at once.',
      open = 'A tallow candle lies wrapped in cloth.',
      remind = 'The fire is still out, and the rain has not stopped.',
      reward = { kind = 'item', id = 'candle_tallow' },
    },
    {
      id = 'lost_flock', title = 'The Lost Flock', needs_item = 'bell_hand',
      key_sprite = 'item_key_iron', key_label = 'Iron key',
      ask = 'Two ewes strayed into the wood this morning. A hand bell would bring them home.',
      give = 'Ring it at the wood edge when the dew falls.',
      open = 'The shepherd purse was under the fleece.',
      reward = { kind = 'coins', min = 12, max = 20 },
    },
    {
      id = 'harvest_lantern', title = 'The Harvest Lantern', needs_item = 'lantern',
      key_sprite = 'item_key_room', key_label = 'Room key',
      ask = 'We cut the last row in the dark. Bring a lantern and the harvest ends tonight.',
      give = 'Leave it at the field gate and it will be found.',
      open = 'A pouch of drying herbs lay over the lid.',
      reward = { kind = 'item', id = 'herb_pouch' },
    },
    {
      id = 'cold_spring', title = 'The Cold Spring', needs_item = 'water_flask',
      key_sprite = 'item_key_chest', key_label = 'Chest key',
      ask = 'The spring runs low and the cattle are restless. Bring a flask of the cold water.',
      give = 'The cattle drink, and they go quiet.',
      open = 'A jar of salve and a pinch of salt.',
      reward = { kind = 'item', id = 'salve' },
    },
    {
      id = 'rat_riddle', title = 'The Rat Riddle', needs_item = 'vial_poison',
      key_sprite = 'item_key_rusty', key_label = 'Rusty key',
      ask = 'The rats have the granary. Bring a vial of the miller poison and there will be an end to them.',
      give = 'Put it by the grain, and never by the milk.',
      open = 'A sack of flour was left as payment.',
      reward = { kind = 'item', id = 'flour_sack' },
    },
    {
      id = 'mill_stone', title = 'The Mill Stone', needs_item = 'hammer',
      key_sprite = 'item_key_iron', key_label = 'Iron key',
      ask = 'The mill stone wants dressing and my hammer is split. Bring me a good one.',
      give = 'The stone will turn true again before None.',
      open = 'The miller chest kept a silver ingot.',
      reward = { kind = 'item', id = 'silver_ingot' },
    },
    {
      id = 'first_apple', title = 'The First Apple', needs_item = 'apple',
      key_sprite = 'item_key_chest', key_label = 'Chest key',
      ask = 'The first apple of the orchard is worth a prayer. Bring me one, ripe.',
      give = 'The orchard has never given earlier.',
      open = 'A pot of honey and a few coins.',
      reward = { kind = 'coins', min = 10, max = 18 },
    },
    {
      id = 'winter_fodder', title = 'The Winter Fodder', needs_item = 'wheat_sheaf',
      key_sprite = 'item_key_gold', key_label = 'Gold key',
      ask = 'The winter is long and the loft is thin. Bring a sheaf and the stall holds.',
      give = 'The stall will hold through the frost now.',
      open = 'The seed chest kept a string of onions.',
      reward = { kind = 'item', id = 'onion_bunch' },
    },
    {
      id = 'fence_post', title = 'The Fence Post', needs_item = 'timber_beam',
      key_sprite = 'item_key_rusty', key_label = 'Rusty key',
      ask = 'The wether broke the fence at the corner. Bring a beam and the pen holds.',
      give = 'Drive it deep and the flock stays in.',
      open = 'A pouch of seed was tucked behind the rail.',
      reward = { kind = 'item', id = 'seed_pouch' },
    },
    {
      id = 'mill_powder', title = 'The Mill Powder', needs_item = 'powder_pouch',
      key_sprite = 'item_key_chest', key_label = 'Chest key',
      ask = 'The weevils are back in the flour. Bring a pouch of powder.',
      give = 'Dust it thin and the flour keeps to the spring.',
      open = 'A few coins were left in the measure.',
      reward = { kind = 'coins', min = 13, max = 21 },
    },
    {
      id = 'trough_lid', title = 'The Trough Lid', needs_item = 'oak_plank',
      key_sprite = 'item_key_room', key_label = 'Room key',
      ask = 'The trough wants a lid before the frost. Bring an oak plank.',
      give = 'Set it loose, so the beasts can lift it.',
      open = 'A sack of flour stood behind the door.',
      reward = { kind = 'item', id = 'flour_sack' },
    },
    {
      id = 'faint_shepherd', title = 'The Faint Shepherd', needs_item = 'smelling_salts',
      key_sprite = 'item_key_iron', key_label = 'Iron key',
      ask = 'The boy went down by the pen this morning. Bring me smelling salts.',
      give = 'He is breathing easy now. Go and I will watch him.',
      open = 'His mother left a handful of coins with the wool.',
      reward = { kind = 'coins', min = 11, max = 19 },
    },
    {
      id = 'harvest_takings', title = 'The Harvest Takings', needs_item = 'strongbox',
      key_sprite = 'item_key_iron', key_label = 'Chest key',
      ask = 'The market money sits loose in a pot. Bring me a strongbox.',
      give = 'Lock it under the loft boards and I sleep.',
      open = 'A silver ingot was kept in it for the finder.',
      reward = { kind = 'item', id = 'silver_ingot' },
    },
    {
      id = 'cow_deal', title = 'The Cow Deal', needs_item = 'parchment_folded',
      key_sprite = 'item_key_gold', key_label = 'Gold key',
      ask = 'I sold the grey cow and I have nothing to write it on. Bring parchment.',
      give = 'The buyer signs it at Terce, before the whole market.',
      open = 'A few coins for the hand that wrote it.',
      reward = { kind = 'coins', min = 15, max = 23 },
    },
  },
  gardener = {
    {
      id = 'cloister_herbs', title = 'The Cloister Herbs', needs_item = 'herb_bundle',
      key_sprite = 'item_key_room', key_label = 'Chest key',
      ask = 'The beds want mint and sage. Bring me a bundle of herbs.',
      give = 'The kitchen will thank you before Sext.',
      open = 'The herb chest holds a sealed vial.',
      reward = { kind = 'item', id = 'elixir' },
    },
    {
      id = 'cold_water', title = 'The Cold Water', needs_item = 'water_flask',
      key_sprite = 'item_key_gold', key_label = 'Chest key',
      ask = 'The beds want watering. Bring me a full water flask.',
      give = 'The well is cold enough to wake the dead.',
      open = 'A tonic was wrapped in linen at the bottom.',
      reward = { kind = 'item', id = 'tonic' },
    },
    {
      id = 'clip_hedge', title = 'The Clipped Hedge', needs_item = 'chisel',
      key_sprite = 'item_key_room', key_label = 'Room key',
      ask = 'The hedge wants clipping before the feast and my edge is gone. Bring a chisel.',
      give = 'Clip it at the corner, where the path turns.',
      open = 'A pouch of herb seed lies in the straw.',
      reward = { kind = 'item', id = 'herb_pouch' },
    },
    {
      id = 'dry_beds', title = 'The Dry Beds', needs_item = 'bucket',
      key_sprite = 'item_key_chest', key_label = 'Chest key',
      ask = 'Every bed by the wall is dry as ash. Bring a bucket and the beds live.',
      give = 'Water them at Vespers and never at noon.',
      open = 'A sealed vial and a little mint.',
      reward = { kind = 'item', id = 'elixir' },
    },
    {
      id = 'broken_bench', title = 'The Broken Bench', needs_item = 'oak_plank',
      key_sprite = 'item_key_rusty', key_label = 'Rusty key',
      ask = 'The bench under the arbour has lost a plank. Bring oak and I will mend it.',
      give = 'Set it before the sisters come out.',
      open = 'A jar of salve was left on the seat.',
      reward = { kind = 'item', id = 'salve' },
    },
    {
      id = 'dark_beds', title = 'The Beds in the Dark', needs_item = 'lantern',
      key_sprite = 'item_key_iron', key_label = 'Iron key',
      ask = 'The beds are tended before Lauds, in the dark. Bring me a lantern.',
      give = 'It will see the snails before they see the leaves.',
      open = 'A pair of gloves and a few coins.',
      reward = { kind = 'coins', min = 12, max = 20 },
    },
    {
      id = 'sweet_linen', title = 'The Sweet Linen', needs_item = 'bottle_perfume',
      key_sprite = 'item_key_gold', key_label = 'Gold key',
      ask = 'The altar flowers and the linen both want something sweet. Bring perfume.',
      give = 'A drop on the linen and the house smells of summer.',
      open = 'A saint medal was wrapped in the cloth.',
      reward = { kind = 'item', id = 'saint_medal' },
    },
    {
      id = 'sowing_seed', title = 'The Sowing Seed', needs_item = 'seed_pouch',
      key_sprite = 'item_key_room', key_label = 'Room key',
      ask = 'The beds want sowing again. Bring a pouch of seed and the garden starts over.',
      give = 'Sow the east bed first, where the wall keeps the frost off.',
      open = 'A bottle of perfume, wrapped in linen.',
      reward = { kind = 'item', id = 'bottle_perfume' },
    },
    {
      id = 'wilted_vine', title = 'The Wilted Vine', needs_item = 'water_flask',
      key_sprite = 'item_key_chest', key_label = 'Chest key',
      ask = 'The vine over the wall is wilting in this heat. Bring a flask of water.',
      give = 'The vine will come back before the bell.',
      open = 'A waxed charm was hidden in the pot.',
      reward = { kind = 'item', id = 'charm_bag' },
    },
    {
      id = 'snail_salt', title = 'The Snails and the Salt', needs_item = 'salt_pouch',
      key_sprite = 'item_key_rusty', key_label = 'Rusty key',
      ask = 'The snails take every leaf. A pouch of salt settles them.',
      give = 'Draw the line at the wall and they turn back.',
      open = 'A roll of good leather lies in the chest.',
      reward = { kind = 'item', id = 'leather_roll' },
    },
    {
      id = 'dead_bough', title = 'The Dead Bough', needs_item = 'saw',
      key_sprite = 'item_key_iron', key_label = 'Iron key',
      ask = 'The dead bough over the well wants coming down. Bring a saw.',
      give = 'Cut it on the side away from the wall.',
      open = 'A jar of seed and a little wax.',
      reward = { kind = 'item', id = 'seed_pouch' },
    },
    {
      id = 'winter_herbs', title = 'The Winter Herbs', needs_item = 'herb_bundle',
      key_sprite = 'item_key_room', key_label = 'Room key',
      ask = 'The winter wants herbs dried for the kitchen. Bring a bundle and we hang it today.',
      give = 'Hang it in the storeroom, out of the damp.',
      open = 'A clay pot of salve, still sealed.',
      reward = { kind = 'item', id = 'salve' },
    },
    {
      id = 'tied_vine', title = 'The Tied Vine', needs_item = 'rope_coil',
      key_sprite = 'item_key_rusty', key_label = 'Rusty key',
      ask = 'The vine will come down with the wind. Bring a rope coil.',
      give = 'Tie it to the iron hook, and not to the wood.',
      open = 'A pouch of herbs was in the straw.',
      reward = { kind = 'item', id = 'herb_pouch' },
    },
    {
      id = 'cut_roses', title = 'The Cut Roses', needs_item = 'bottle_empty',
      key_sprite = 'item_key_chest', key_label = 'Chest key',
      ask = 'The roses are open and the house has no bottle. Bring an empty one.',
      give = 'Cut them at dawn and they last the octave.',
      open = 'A sealed vial of tonic lay in the linen.',
      reward = { kind = 'item', id = 'tonic' },
    },
    {
      id = 'garden_apron', title = 'The Garden Apron', needs_item = 'leather_roll',
      key_sprite = 'item_key_room', key_label = 'Room key',
      ask = 'My apron is in rags and the thorns are not kind. Bring leather.',
      give = 'A roll of good leather and I work another year.',
      open = 'A jar of salve, paid by the sister.',
      reward = { kind = 'item', id = 'salve' },
    },
    {
      id = 'small_retort', title = 'The Small Retort', needs_item = 'retort_small',
      key_sprite = 'item_key_gold', key_label = 'Gold key',
      ask = 'The herb water wants distilling. Bring me a small retort.',
      give = 'It will draw the mint clean before the bell.',
      open = 'A bottle of perfume was wrapped in the cloth.',
      reward = { kind = 'item', id = 'bottle_perfume' },
    },
    {
      id = 'leaf_fire', title = 'The Fire of Leaves', needs_item = 'tinderbox',
      key_sprite = 'item_key_iron', key_label = 'Iron key',
      ask = 'The leaves want burning before they rot. Bring a tinderbox.',
      give = 'Start it at the corner, away from the wall.',
      open = 'A waxed charm was hidden in the ash.',
      reward = { kind = 'item', id = 'charm_bag' },
    },
    {
      id = 'pea_stakes', title = 'The Pea Stakes', needs_item = 'hammer',
      key_sprite = 'item_key_chest', key_label = 'Chest key',
      ask = 'The peas are down and I have no mallet. Bring a hammer.',
      give = 'Stake them twice their height and they climb.',
      open = 'A pouch of seed and a few coins were in the basket.',
      reward = { kind = 'coins', min = 12, max = 20 },
    },
  },
  monk = {
    {
      id = 'abbey_chronicle', title = 'The Abbey Chronicle', needs_item = 'candle_blessed',
      key_sprite = 'item_key_gold', key_label = 'Vault key',
      ask = 'The oldest page is missing from our chronicle. Bring a blessed candle for the vault.',
      give = 'The chronicle names a well that never dried.',
      open = 'The lost chronicle lies open on the velvet.',
      reward = { kind = 'item', id = 'book_chronicle' },
    },
    {
      id = 'chapel_bell', title = 'The Chapel Bell', needs_item = 'prayer_beads',
      key_sprite = 'item_key_gold', key_label = 'Chest key',
      ask = 'The chapel bell waits for the office. Bring me the prayer beads.',
      give = 'The office is kept at the eighth hour.',
      open = 'A vial of holy water rests among the candles.',
      reward = { kind = 'item', id = 'holy_water' },
    },
    {
      id = 'last_page', title = 'The Last Page', needs_item = 'incense_bundle',
      key_sprite = 'item_key_room', key_label = 'Chest key',
      ask = 'The ink dries on the last page. Bring incense for the copy room.',
      give = 'Keep to the wall on the stairs below.',
      open = 'A scroll of light is rolled in the chest.',
      reward = { kind = 'item', id = 'spell_scroll_light' },
    },
    {
      id = 'copy_ink', title = 'The Copy Room Ink', needs_item = 'inkwell_quill',
      key_sprite = 'item_key_room', key_label = 'Room key',
      ask = 'The ink dries on the last page and the quill is worn to nothing. Bring ink and a quill.',
      give = 'The copy room will work until None.',
      open = 'A prayer book lies open beside a blank scroll.',
      reward = { kind = 'item', id = 'book_prayer' },
    },
    {
      id = 'chapel_censer', title = 'The Chapel Censer', needs_item = 'censer',
      key_sprite = 'item_key_gold', key_label = 'Gold key',
      ask = 'The chapel has no censer for the feast of the abbey. Bring one from the store.',
      give = 'Swing it at the altar and the whole church is sweeter.',
      open = 'A medallion of the house lies in the silk.',
      reward = { kind = 'item', id = 'medallion' },
    },
    {
      id = 'altar_chalice', title = 'The Altar Chalice', needs_item = 'chalice',
      key_sprite = 'item_key_chest', key_label = 'Chest key',
      ask = 'The good chalice went to the castle and never came back. Bring another.',
      give = 'The office will be sung at the altar once more.',
      open = 'A sealed letter was hidden under the cloth.',
      reward = { kind = 'item', id = 'letter_sealed' },
    },
    {
      id = 'empty_reliquary', title = 'The Empty Reliquary', needs_item = 'relic_bone',
      key_sprite = 'item_key_iron', key_label = 'Iron key',
      ask = 'The reliquary is empty and the pilgrims have gone home. Bring a relic for the vigil.',
      give = 'The sisters will keep the vigil tonight.',
      open = 'A medallion and a few coins lie inside.',
      reward = { kind = 'coins', min = 18, max = 28 },
    },
    {
      id = 'abbey_wax', title = 'The Wax of the Seal', needs_item = 'seal_wax',
      key_sprite = 'item_key_rusty', key_label = 'Rusty key',
      ask = 'The letters go out unsealed. Bring wax and the house keeps its word.',
      give = 'Press the seal while the wax is warm.',
      open = 'A letter sealed for the bishop lies within.',
      reward = { kind = 'item', id = 'letter_sealed' },
    },
    {
      id = 'missing_grammar', title = 'The Missing Grammar', needs_item = 'book_grimoire',
      key_sprite = 'item_key_room', key_label = 'Room key',
      ask = 'The scriptorium lacks a grammar and the master is angry. Bring a book.',
      give = 'The master will copy it before the week is out.',
      open = 'A sealed scroll of the house was kept inside.',
      reward = { kind = 'item', id = 'scroll_sealed' },
    },
    {
      id = 'vigil_candle', title = 'The Vigil Candle', needs_item = 'candle_tallow',
      key_sprite = 'item_key_chest', key_label = 'Chest key',
      ask = 'The vigil is kept all night and the tallow is out. Bring a candle.',
      give = 'One candle for the vigil and one for the poor.',
      open = 'A few coins were left for the poor box.',
      reward = { kind = 'coins', min = 12, max = 20 },
    },
    {
      id = 'pilgrim_font', title = 'The Pilgrim Font', needs_item = 'holy_water',
      key_sprite = 'item_key_gold', key_label = 'Gold key',
      ask = 'The pilgrims drink from the well and go away sick. Bring holy water for the font.',
      give = 'The font is full and the sick may drink.',
      open = 'A saint medal was left on the rim.',
      reward = { kind = 'item', id = 'saint_medal' },
    },
    {
      id = 'stray_token', title = 'The Stray Token', needs_item = 'token_abbey',
      key_sprite = 'item_key_iron', key_label = 'Iron key',
      ask = 'A traveller left his token of the abbey at the gate. Bring it back to the house.',
      give = 'The token opens our doors to him again.',
      open = 'An amulet of the house lies in the chest.',
      reward = { kind = 'item', id = 'amulet' },
    },
    {
      id = 'cellarer_ledger', title = 'The Cellarer Ledger', needs_item = 'ledger',
      key_sprite = 'item_key_chest', key_label = 'Chest key',
      ask = 'The cellarer cannot read the old hand. Bring the ledger from the vault.',
      give = 'The cellarer will read it before Sext.',
      open = 'A pouch of coins lies tucked in the cover.',
      reward = { kind = 'coins', min = 20, max = 30 },
    },
    {
      id = 'bell_rope', title = 'The Bell Rope', needs_item = 'rope_coil',
      key_sprite = 'item_key_iron', key_label = 'Iron key',
      ask = 'The rope of the bell has frayed to a thread. Bring a coil of rope.',
      give = 'Pull it once and the valley will hear.',
      open = 'A candle of the vigil and a few coins.',
      reward = { kind = 'coins', min = 14, max = 22 },
    },
    {
      id = 'copy_bishop', title = 'The Copy for the Bishop', needs_item = 'parchment_folded',
      key_sprite = 'item_key_room', key_label = 'Room key',
      ask = 'The letter to the bishop has no skin to be written on. Bring parchment.',
      give = 'It goes north with the first light.',
      open = 'A prayer book was kept in the press.',
      reward = { kind = 'item', id = 'book_prayer' },
    },
    {
      id = 'book_of_beasts', title = 'The Book of Beasts', needs_item = 'book_bestiary',
      key_sprite = 'item_key_gold', key_label = 'Gold key',
      ask = 'A brother swears there is a book of beasts in the ruins. Bring it.',
      give = 'It will be read aloud at supper tonight.',
      open = 'A sealed scroll was rolled in the cover.',
      reward = { kind = 'item', id = 'scroll_sealed' },
    },
    {
      id = 'pilgrim_staff', title = 'The Pilgrim Staff', needs_item = 'staff',
      key_sprite = 'item_key_chest', key_label = 'Chest key',
      ask = 'A pilgrim left this morning with nothing to lean on. Bring a staff.',
      give = 'He waits at the gate. Bless you for it.',
      open = 'A medal of the house was left as thanks.',
      reward = { kind = 'item', id = 'saint_medal' },
    },
    {
      id = 'guest_goblet', title = 'The Guest Goblet', needs_item = 'goblet',
      key_sprite = 'item_key_iron', key_label = 'Iron key',
      ask = 'The abbot drinks from a cup of clay. Bring a goblet for the table.',
      give = 'Pewter or better, so the guest does not look at the floor.',
      open = 'A letter, sealed and unread, was under the plate.',
      reward = { kind = 'item', id = 'letter_sealed' },
    },
    {
      id = 'vigil_hourglass', title = 'The Hourglass of the Vigil', needs_item = 'hourglass',
      key_sprite = 'item_key_room', key_label = 'Room key',
      ask = 'We keep the vigil by guesswork. Bring an hourglass and the hours turn true.',
      give = 'Set it on the lectern and wake me when it runs.',
      open = 'A scroll of light was kept in the sacristy press.',
      reward = { kind = 'item', id = 'spell_scroll_light' },
    },
  },
  tavern_keeper = {
    {
      id = 'hooded_guest', title = 'The Hooded Guest',
      key_sprite = 'item_key_room', key_label = 'Chest key',
      give = 'The hooded guest paid for a room and never came down. His key is yours.',
      open = 'A goblet from the stranger lies inside.',
      remind = 'The door upstairs is still locked.',
      reward = { kind = 'item', id = 'goblet' },
    },
    {
      id = 'locked_room', title = 'The Locked Room',
      key_sprite = 'item_key_rusty', key_label = 'Chest key',
      give = "The key was never on the hook. Try the old chest for the stranger's things.",
      open = 'A flask of tonic still stands upright.',
      remind = 'The key is not on the hook, but the chest keeps hope.',
      reward = { kind = 'item', id = 'tonic' },
    },
    {
      id = 'ale_at_dusk', title = 'The Ale at Dusk', needs_item = 'ale',
      key_sprite = 'item_key_room', key_label = 'Room key',
      ask = 'The jug is dry and the guests are coming. Bring an ale and I will pour.',
      give = 'The first cup goes on the house.',
      open = 'A few coins were left on the barrel head.',
      reward = { kind = 'coins', min = 8, max = 16 },
    },
    {
      id = 'bread_for_supper', title = 'The Bread for Supper', needs_item = 'bread',
      key_sprite = 'item_key_chest', key_label = 'Chest key',
      ask = 'The bread is not baked and the table is laid. Bring a loaf.',
      give = 'Break it at the top of the table.',
      open = 'A goblet was rolled in the cloth.',
      reward = { kind = 'item', id = 'goblet' },
    },
    {
      id = 'cheese_for_the_road', title = 'The Cheese for the Road', needs_item = 'cheese',
      key_sprite = 'item_key_rusty', key_label = 'Rusty key',
      ask = 'A pilgrim leaves at first light and takes nothing. Bring a cheese for him.',
      give = 'He will carry it to the next town and tell of this house.',
      open = 'A coin pouch was left for the keeper.',
      reward = { kind = 'item', id = 'coin_pouch' },
    },
    {
      id = 'stew_at_none', title = 'The Stew at None', needs_item = 'stew_bowl',
      key_sprite = 'item_key_iron', key_label = 'Iron key',
      ask = 'The pot is empty and the guard is hungry. Bring a bowl of stew.',
      give = 'The guard eats and the door stays watched.',
      open = 'A flask of tonic stands upright in the chest.',
      reward = { kind = 'item', id = 'tonic' },
    },
    {
      id = 'flour_for_bread', title = 'The Flour for the Bread', needs_item = 'flour_sack',
      key_sprite = 'item_key_chest', key_label = 'Chest key',
      ask = 'The baker is at the door and the flour is done. Bring a sack.',
      give = 'The oven will not go cold today.',
      open = 'A bottle of perfume was left as thanks.',
      reward = { kind = 'item', id = 'bottle_perfume' },
    },
    {
      id = 'keeper_accounts', title = 'The Keeper Accounts', needs_item = 'coin_pouch',
      key_sprite = 'item_key_rusty', key_label = 'Rusty key',
      ask = 'The accounts are short at the end of the week. Bring the coin pouch from the drawer.',
      give = 'The count will come out right after all.',
      open = 'A token of the merchants was hidden inside.',
      reward = { kind = 'item', id = 'token_merchant' },
    },
    {
      id = 'stair_lantern', title = 'The Stair Lantern', needs_item = 'lantern',
      key_sprite = 'item_key_room', key_label = 'Room key',
      ask = 'The guests come down the stairs in the dark and stumble. Bring a lantern.',
      give = 'It hangs at the stair and the house is cheerful.',
      open = 'A red bottle of wine lies wrapped in straw.',
      reward = { kind = 'item', id = 'potion' },
    },
    {
      id = 'sticky_benches', title = 'The Sticky Benches', needs_item = 'wax_stick',
      key_sprite = 'item_key_iron', key_label = 'Iron key',
      ask = 'The benches by the hearth are sticky and the pots want sealing. Bring wax.',
      give = 'The hearth will shine again before Vespers.',
      open = 'A few coins lay in the drawer.',
      reward = { kind = 'coins', min = 10, max = 18 },
    },
    {
      id = 'sweet_for_the_lane', title = 'Something Sweet', needs_item = 'apple',
      key_sprite = 'item_key_chest', key_label = 'Chest key',
      ask = 'The children of the lane want something sweet. Bring an apple.',
      give = 'They will remember it a week.',
      open = 'A small charm lies in the cloth.',
      reward = { kind = 'item', id = 'charm_bag' },
    },
    {
      id = 'onions_for_the_pot', title = 'The Onions for the Pot', needs_item = 'onion_bunch',
      key_sprite = 'item_key_gold', key_label = 'Gold key',
      ask = 'The pot wants onions and the garden has given none. Bring a bunch.',
      give = 'The whole street smells of supper.',
      open = 'A handful of coins was left for the onions.',
      reward = { kind = 'coins', min = 9, max = 17 },
    },
    {
      id = 'barley_brew', title = 'The Barley for the Brew', needs_item = 'barley_sack',
      key_sprite = 'item_key_chest', key_label = 'Chest key',
      ask = 'The brew is short and the fair is Thursday. Bring a sack of barley.',
      give = 'It goes in the tun tonight and drinks at the fair.',
      open = 'A few coins were left in the till for it.',
      reward = { kind = 'coins', min = 10, max = 18 },
    },
    {
      id = 'clean_water', title = 'The Clean Water', needs_item = 'water_flask',
      key_sprite = 'item_key_room', key_label = 'Room key',
      ask = 'The well runs low and the guests can taste it. Bring clear water.',
      give = 'The kettle will take it without a word.',
      open = 'A tonic of the house was behind the keg.',
      reward = { kind = 'item', id = 'tonic' },
    },
    {
      id = 'herbs_for_stew', title = 'The Herbs for the Pot', needs_item = 'herb_bundle',
      key_sprite = 'item_key_gold', key_label = 'Gold key',
      ask = 'The stew is a broth and nothing more. Bring me a bundle of herbs.',
      give = 'Mint and sage, and the room will eat it.',
      open = 'A sealed vial was under the board.',
      reward = { kind = 'item', id = 'elixir' },
    },
    {
      id = 'small_beer_bottle', title = 'The Empty Bottle', needs_item = 'bottle_empty',
      key_sprite = 'item_key_rusty', key_label = 'Rusty key',
      ask = 'The small beer has nothing to be drawn into. Bring an empty bottle.',
      give = 'Fill it at the tun and set it on the bar.',
      open = 'A perfume came in the crate that carried the corks.',
      reward = { kind = 'item', id = 'bottle_perfume' },
    },
    {
      id = 'sign_rope', title = 'The Rope of the Sign', needs_item = 'rope_coil',
      key_sprite = 'item_key_iron', key_label = 'Iron key',
      ask = 'The sign hangs by a thread and the lane cannot find us. Bring a rope.',
      give = 'Hang it facing the market side.',
      open = 'A few coins rattled out of the old pouch.',
      reward = { kind = 'coins', min = 9, max = 17 },
    },
    {
      id = 'fainting_guest', title = 'The Fainting Guest', needs_item = 'smelling_salts',
      key_sprite = 'item_key_chest', key_label = 'Chest key',
      ask = 'A guest went grey at the fire. Bring smelling salts.',
      give = 'He is up and asking for the bill, so he lives.',
      open = 'A goblet was left on the table by his party.',
      reward = { kind = 'item', id = 'goblet' },
    },
  },
  merchant = {
    {
      id = 'lost_caravan', title = 'The Lost Caravan', needs_item = 'lamp_oil',
      key_sprite = 'item_key_chest', key_label = 'Chest key',
      ask = 'My caravan lost lamp oil in the river mud. Bring a flask and I will make it worth your while.',
      give = 'The cart went down beyond the bridge.',
      open = 'Silver from the caravan lies in the chest.',
      reward = { kind = 'item', id = 'silver_ingot' },
    },
    {
      id = 'market_salt', title = 'The Market Salt', needs_item = 'salt_pouch',
      key_sprite = 'item_key_gold', key_label = 'Chest key',
      ask = 'The best salt never reached my stall. Bring a salt pouch and the key is yours.',
      give = 'The merchant keeps the best salt under the counter.',
      open = 'A cut gem was sewn into the lining.',
      reward = { kind = 'item', id = 'gem' },
    },
    {
      id = 'carter_compass', title = 'The Carter Compass', needs_item = 'compass',
      key_sprite = 'item_key_chest', key_label = 'Chest key',
      ask = 'The carter cannot read the road at night. Bring a compass.',
      give = 'He will find the north ford at least.',
      open = 'A rolled map was left in the chest.',
      reward = { kind = 'item', id = 'map_rolled' },
    },
    {
      id = 'second_ledger', title = 'The Second Ledger', needs_item = 'ledger',
      key_sprite = 'item_key_gold', key_label = 'Gold key',
      ask = 'My ledger went down the road with the cart. Bring another and the count goes on.',
      give = 'The count will be short, but it will be honest.',
      open = 'A token of the merchants lies in the lining.',
      reward = { kind = 'item', id = 'token_merchant' },
    },
    {
      id = 'sealed_to_the_castle', title = 'Sealed to the Castle', needs_item = 'letter_sealed',
      key_sprite = 'item_key_room', key_label = 'Room key',
      ask = 'The letter must go sealed to the castle and I have none to hand. Bring a sealed letter.',
      give = 'The guard will carry it at Terce.',
      open = 'A few coins and a bottle of perfume.',
      reward = { kind = 'item', id = 'bottle_perfume' },
    },
    {
      id = 'market_contract', title = 'The Market Contract', needs_item = 'contract',
      key_sprite = 'item_key_rusty', key_label = 'Rusty key',
      ask = 'The smith and I agree in the market and not in the air. Bring a contract.',
      give = 'Both marks are made and both are kept.',
      open = 'A pouch of coins was tucked in the fold.',
      reward = { kind = 'item', id = 'coin_pouch' },
    },
    {
      id = 'ford_spyglass', title = 'The Ford Spyglass', needs_item = 'spyglass',
      key_sprite = 'item_key_chest', key_label = 'Chest key',
      ask = 'The ford is often cut and I do not send a cart blind. Bring a spyglass.',
      give = 'I will see the water from the stall.',
      open = 'A map fragment was left inside.',
      reward = { kind = 'item', id = 'map_fragment' },
    },
    {
      id = 'papers_case', title = 'The Case of the Papers', needs_item = 'scroll_case',
      key_sprite = 'item_key_iron', key_label = 'Iron key',
      ask = 'The papers of the caravan are in my coat, and the rain is against us. Bring a case.',
      give = 'The papers will keep dry to the next town.',
      open = 'A blank scroll was in the case.',
      reward = { kind = 'item', id = 'scroll_blank' },
    },
    {
      id = 'ring_for_the_lady', title = 'The Ring for the Lady', needs_item = 'gold_ring',
      key_sprite = 'item_key_gold', key_label = 'Gold key',
      ask = 'A ring was promised to the lady of the castle and the goldsmith is gone. Bring a gold ring.',
      give = 'The sale is made and both sides agree.',
      open = 'A pouch of coins lies in the velvet.',
      reward = { kind = 'coins', min = 22, max = 34 },
    },
    {
      id = 'salt_for_the_feast', title = 'The Salt for the Feast', needs_item = 'salt_pouch',
      key_sprite = 'item_key_chest', key_label = 'Chest key',
      ask = 'The abbey wants salt for the feast and my cart lost its bags. Bring a pouch.',
      give = 'The feast will have its taste at last.',
      open = 'A flask of holy water was left as payment.',
      reward = { kind = 'item', id = 'holy_water' },
    },
    {
      id = 'lamp_after_vespers', title = 'The Lamp after Vespers', needs_item = 'lamp_oil',
      key_sprite = 'item_key_rusty', key_label = 'Rusty key',
      ask = 'The stall cannot be kept lit after Vespers. Bring a flask of oil.',
      give = 'Now I can count and weigh after the bell.',
      open = 'A cut jewel was hidden in the lining.',
      reward = { kind = 'item', id = 'gem' },
    },
    {
      id = 'papers_of_trade', title = 'The Papers of Trade', needs_item = 'writ',
      key_sprite = 'item_key_gate', key_label = 'Gate key',
      ask = 'The guard asks for my papers and I left the writ in the chest. Bring a writ.',
      give = 'The wagon goes through the gate without a word.',
      open = 'A few coins and a small amulet.',
      reward = { kind = 'item', id = 'amulet' },
    },
    {
      id = 'lost_token', title = 'The Merchant Token', needs_item = 'token_merchant',
      key_sprite = 'item_key_iron', key_label = 'Iron key',
      ask = 'The toll-keeper knows my token and I have lost it. Bring one.',
      give = 'Show it at the gate and the cart rolls free.',
      open = 'A gem was kept in the strongbox as credit.',
      reward = { kind = 'item', id = 'gem' },
    },
    {
      id = 'fair_hourglass', title = 'The Hourglass of the Fair', needs_item = 'hourglass',
      key_sprite = 'item_key_gold', key_label = 'Gold key',
      ask = 'The fair sells by the hour and mine is broken. Bring an hourglass.',
      give = 'Each turn of the glass is a price I can hold.',
      open = 'A few coins were tied in the ledger ribbon.',
      reward = { kind = 'coins', min = 18, max = 28 },
    },
    {
      id = 'bill_of_lading', title = 'The Bill of Lading', needs_item = 'parchment_folded',
      key_sprite = 'item_key_chest', key_label = 'Chest key',
      ask = 'The carter will not load the salt without papers. Bring parchment.',
      give = 'Write it and he signs it with his thumb.',
      open = 'A pouch of coin was sewn into the cover.',
      reward = { kind = 'item', id = 'coin_pouch' },
    },
    {
      id = 'seal_of_wax', title = 'The Wax of the Pact', needs_item = 'seal_wax',
      key_sprite = 'item_key_room', key_label = 'Room key',
      ask = 'The pact wants a seal and my wax was sold. Bring wax.',
      give = 'Press it while it is warm and the bargain holds.',
      open = 'A rolled map was left in the chest by a dealer.',
      reward = { kind = 'item', id = 'map_rolled' },
    },
    {
      id = 'takings_box', title = 'The Strongbox of the Stall', needs_item = 'strongbox',
      key_sprite = 'item_key_rusty', key_label = 'Rusty key',
      ask = 'The takings ride in a cloth bag. Bring a strongbox for the stall.',
      give = 'The lid turns down and the stall sleeps easy.',
      open = 'A silver ingot was already under the tray.',
      reward = { kind = 'item', id = 'silver_ingot' },
    },
    {
      id = 'silver_to_weigh', title = 'The Silver to Weigh', needs_item = 'silver_ingot',
      key_sprite = 'item_key_chest', key_label = 'Chest key',
      ask = 'A buyer wants to see silver before he opens his purse. Bring an ingot.',
      give = 'He weighed it twice and paid in gold.',
      open = 'A cut of the profit was left in the till.',
      reward = { kind = 'coins', min = 22, max = 34 },
    },
  },
  nobleman = {
    {
      id = 'vault_lamp', title = 'The Vault Lamp', needs_item = 'lamp_oil',
      key_sprite = 'item_key_gold', key_label = 'Chest key',
      ask = 'The vault is dark and the treasurer counts every coin twice. Bring lamp oil for the lamp.',
      give = 'One day a coin will buy a lamp for the vault.',
      open = 'The crown of the absent king rests on the velvet.',
      reward = { kind = 'item', id = 'crown' },
    },
    {
      id = 'kings_signet', title = "The King's Signet", needs_item = 'signet_ring',
      key_sprite = 'item_key_chest', key_label = 'Chest key',
      ask = 'The king rode north and left his seal behind. Bring the signet ring to the hall.',
      give = 'The watch keeps his chair warm and his cup empty.',
      open = "The treasurer pays only those who bring the king's mark.",
      remind = 'The king has not returned; his seal still opens the hall.',
      reward = { kind = 'coins', min = 20, max = 32 },
    },
    {
      id = 'house_deed', title = 'The House Deed', needs_item = 'deed',
      key_sprite = 'item_key_chest', key_label = 'Chest key',
      ask = 'The land is held by a deed and the deed is lost. Bring a deed and the house is safe.',
      give = 'The hall will hold the land another generation.',
      open = 'A gold ring lay on the velvet.',
      reward = { kind = 'item', id = 'gold_ring' },
    },
    {
      id = 'town_charter', title = 'The Town Charter', needs_item = 'charter',
      key_sprite = 'item_key_gold', key_label = 'Gold key',
      ask = 'The charter of the town is missing from the hall and the wool trade suffers. Find it.',
      give = 'The town will pay its dues with a better face.',
      open = 'A pouch of coins lies under the seal.',
      reward = { kind = 'coins', min = 24, max = 36 },
    },
    {
      id = 'seal_to_the_north', title = 'The Seal to the North', needs_item = 'seal_royal',
      key_sprite = 'item_key_gold', key_label = 'Gold key',
      ask = 'The seal of the king is needed to send a letter north. Bring the royal seal.',
      give = 'The messenger leaves at first light.',
      open = 'A folded letter lies in the box.',
      reward = { kind = 'item', id = 'letter_folded' },
    },
    {
      id = 'false_seal', title = 'The False Seal', needs_item = 'seal_impression',
      key_sprite = 'item_key_rusty', key_label = 'Rusty key',
      ask = 'A stranger passed a letter with a false seal. Bring the impression of a true one.',
      give = 'Now I know what a true seal looks like.',
      open = 'A medallion of the house was hidden inside.',
      reward = { kind = 'item', id = 'medallion' },
    },
    {
      id = 'ring_of_the_heir', title = 'The Ring of the Heir', needs_item = 'ring_royal',
      key_sprite = 'item_key_chest', key_label = 'Chest key',
      ask = 'The heir is of age and wears no ring. Bring the royal ring from the vault.',
      give = 'The hall will swear to him at the door.',
      open = 'An orb of the house lies in the chest.',
      reward = { kind = 'item', id = 'orb' },
    },
    {
      id = 'orb_of_the_house', title = 'The Orb of the House', needs_item = 'orb_royal',
      key_sprite = 'item_key_gold', key_label = 'Gold key',
      ask = 'The regalia are scattered and the orb is gone from its cushion. Bring it back.',
      give = 'The hall is whole again, or nearly.',
      open = 'A gold ingot lies on the velvet.',
      reward = { kind = 'item', id = 'gold_ingot' },
    },
    {
      id = 'sceptre_to_the_hall', title = 'The Sceptre to the Hall', needs_item = 'scepter',
      key_sprite = 'item_key_gold', key_label = 'Gold key',
      ask = 'A steward lent the sceptre and never brought it back. Bring a sceptre to the hall.',
      give = 'The seat of judgement is not empty tonight.',
      open = 'A sigil stone of the house lay inside.',
      reward = { kind = 'item', id = 'sigil_stone' },
    },
    {
      id = 'the_great_lamp', title = 'The Great Lamp', needs_item = 'lamp_oil',
      key_sprite = 'item_key_room', key_label = 'Room key',
      ask = 'The great hall is dark before Terce and the guests are coming. Bring lamp oil.',
      give = 'Light the lamps before the bell and the hall wakes.',
      open = 'A jewel was sewn into the lining.',
      reward = { kind = 'item', id = 'jewel' },
    },
    {
      id = 'two_ledgers', title = 'The Two Ledgers', needs_item = 'ledger',
      key_sprite = 'item_key_iron', key_label = 'Iron key',
      ask = 'The steward keeps two books and one is false. Bring the ledger and I will know which.',
      give = 'The true count will be read at None.',
      open = 'A sealed letter was left in the cover.',
      reward = { kind = 'item', id = 'letter_sealed' },
    },
    {
      id = 'map_of_the_valley', title = 'The Map of the Valley', needs_item = 'map_rolled',
      key_sprite = 'item_key_chest', key_label = 'Chest key',
      ask = 'The ways of the valley are drawn in a map that is lost. Bring a rolled map.',
      give = 'The hall will send its riders by the high road.',
      open = 'A spyglass of the guard lay beside it.',
      reward = { kind = 'item', id = 'spyglass' },
    },
    {
      id = 'ring_not_mine', title = 'The Ring That Is Not Mine', needs_item = 'signet_ring',
      key_sprite = 'item_key_gold', key_label = 'Gold key',
      ask = 'A letter went out under a ring that is not mine. Bring the signet.',
      give = 'Turn it to the light and we will see whose hand it was.',
      open = 'A coin of the old king was kept in the coffer.',
      reward = { kind = 'item', id = 'coin_stack' },
    },
    {
      id = 'sword_to_swear', title = 'The Sword the Captain Swore On', needs_item = 'sword',
      key_sprite = 'item_key_iron', key_label = 'Iron key',
      ask = 'The captain has no blade to swear on. Bring a sword.',
      give = 'He kneels at the door with it and the guard is his again.',
      open = 'A guard token was left on the table.',
      reward = { kind = 'item', id = 'token_guard' },
    },
    {
      id = 'gem_of_the_collar', title = 'The Gem of the Collar', needs_item = 'gem',
      key_sprite = 'item_key_chest', key_label = 'Chest key',
      ask = 'A stone fell from the collar of the countess. Bring a gem of the same water.',
      give = 'She will wear it at Vespers and no one will know.',
      open = 'A jewel of the house was paid for the find.',
      reward = { kind = 'item', id = 'jewel' },
    },
    {
      id = 'coins_for_the_fine', title = 'The Coins for the Fine', needs_item = 'coin_stack',
      key_sprite = 'item_key_rusty', key_label = 'Rusty key',
      ask = 'The fine of the court is paid in loose coin. Bring a stack of coins.',
      give = 'Counted at the table and the clerk writes it down.',
      open = 'A letter was sealed and sent with the rest.',
      reward = { kind = 'item', id = 'letter_folded' },
    },
    {
      id = 'steward_staff', title = 'The Staff of the Steward', needs_item = 'staff',
      key_sprite = 'item_key_room', key_label = 'Room key',
      ask = 'The steward walks the valley with nothing in his hand. Bring a staff.',
      give = 'He will lean on it and forget that it was asked.',
      open = 'A seal of the court was hidden in the chest.',
      reward = { kind = 'item', id = 'seal_impression' },
    },
    {
      id = 'messenger_letter', title = 'The Letter to the North', needs_item = 'letter_folded',
      key_sprite = 'item_key_gate', key_label = 'Gate key',
      ask = 'The messenger will not carry a loose sheet north. Bring a folded letter.',
      give = 'It rides at dawn with the post.',
      open = 'A rolled map of the valley was under the cover.',
      reward = { kind = 'item', id = 'map_rolled' },
    },
  },
}

local kStoryById = {}
for _, list in pairs(kStories) do
  for i = 1, #list do kStoryById[list[i].id] = list[i] end
end

local state = {
  missions = {},
  saved = {},
  current = nil,
  on_chest = nil,
}

local function hash(seed, salt)
  local n = tonumber(seed) or 0
  local h = ((n % 2147483647) * 17 + (salt or 0) * 131) % 2147483647
  return (h * 1103515245 + 12345) % 2147483647
end

local function room_name(room)
  return tostring(room.name or room.role or 'room'):gsub('_', ' ')
end

local function key_id(seed)
  return 'missionkey' .. tostring(seed) .. '1'
end

-- **The key says what it opens**: a quest key is neither eaten nor dropped, so the drawer showed no menu at all
-- when it was tapped (the owner: «no té menú quan faig un toc sobre la icona de la bossa»). It carries `use` and
-- the room of its chest, and `kItems.use` answers with the one sentence that says where it goes.
local function register_key_id(id, label, sprite, where)
  kItems.register(id, {
    label = label or 'Chest key', sprite = sprite or 'item_key_chest',
    type = 'quest', quest = true, use = 'quest', where = where, buy = 0, sell = 0,
  })
end

local function register_key(mission)
  register_key_id(mission.key_id, mission.key_label, mission.key_sprite, mission.target_name)
end

local function distances(world)
  local adj, dist = {}, {}
  for i = 1, #world.rooms do adj[i] = {} end
  for i = 1, #world.rooms do
    local list = world.rooms[i].door_list or {}
    for j = 1, #list do
      local to = list[j].to_room
      if to ~= nil and world.rooms[to] ~= nil then adj[i][#adj[i] + 1] = to end
    end
  end
  local queue, head = {}, 1
  if world.start ~= nil and adj[world.start] ~= nil then
    dist[world.start] = 0
    queue[1] = world.start
  end
  while head <= #queue do
    local at = queue[head]
    head = head + 1
    for i = 1, #adj[at] do
      local to = adj[at][i]
      if dist[to] == nil then
        dist[to] = dist[at] + 1
        queue[#queue + 1] = to
      end
    end
  end
  return dist
end

local function choose_giver(world, seed, dist)
  local function collect(skip_start)
    local out = {}
    for id = 1, #world.rooms do
      local room = world.rooms[id]
      local kind = kGivers[room.role]
      if kind ~= nil and dist[id] ~= nil and not (skip_start and id == world.start) then
        out[#out + 1] = { id = id, kind = kind, dist = dist[id] }
      end
    end
    return out
  end
  local list = collect(true)
  if #list == 0 then list = collect(false) end
  table.sort(list, function(a, b)
    if a.dist ~= b.dist then return a.dist < b.dist end
    return a.id < b.id
  end)
  if #list == 0 then return nil end
  return list[(hash(seed, 11) % #list) + 1]
end

local function choose_target(world, seed, giver_id, dist)
  local list = {}
  local function add_room(id)
    local room = world.rooms[id]
    if id ~= giver_id and dist[id] ~= nil then
      local area = (room.w or 0) * (room.h or 0)
      if room.role ~= 'corridor' and area >= 30 then
        list[#list + 1] = { id = id, room = room }
      end
    end
  end
  for id = 1, #world.rooms do add_room(id) end
  if #list == 0 then
    for id = 1, #world.rooms do
      local room = world.rooms[id]
      if id ~= giver_id and dist[id] ~= nil and room.role ~= 'corridor' then
        list[#list + 1] = { id = id, room = room }
      end
    end
  end
  if #list == 0 then
    for id = 1, #world.rooms do add_room(id) end
  end
  if #list == 0 then return nil end
  table.sort(list, function(a, b) return a.id < b.id end)
  return list[(hash(seed, 29) % #list) + 1]
end

function M.giver_kind(role)
  return kGivers[role]
end

function M.choose_story(kind, seed)
  local list = kStories[kind] or kStories.farmer
  return list[(hash(seed, 17) % #list) + 1]
end

function M.choose_reward(seed, story)
  local pick = story ~= nil and story.reward or nil
  if pick == nil then
    pick = kRewards[(hash(seed, 41) % #kRewards) + 1]
  end
  if pick.kind == 'coins' then
    local min = pick.min or 12
    local max = pick.max or 24
    local span = max - min + 1
    return { kind = 'coins', amount = min + (hash(seed, 43) % span) }
  end
  return { kind = 'item', id = pick.id }
end

-- **The mission the game generator asked for**: the requirements list of the run already placed the giver and
-- the chest room while the zones made their rooms, so the mission is read back from it.
local function from_requirements(world, seed)
  local reqs = (world ~= nil) and world.requirements or nil
  if reqs == nil then return nil end
  local giver_room, giver_kind, chest_room, story = nil, nil, nil, nil
  for i = 1, #reqs do
    local req = reqs[i]
    if req.kind == 'character' and req.room ~= nil then
      giver_room, giver_kind = req.room, req.giver_kind
    elseif req.kind == 'location' and req.as == 'chest' and req.room ~= nil then
      chest_room = req.room
    elseif req.kind == 'story' then
      story = req
    end
  end
  if giver_room == nil or chest_room == nil or story == nil or giver_kind == nil then return nil end
  local target = world.rooms[chest_room]
  if target == nil or world.rooms[giver_room] == nil then return nil end
  local mission = {
    seed = seed,
    id = 'm1',
    giver_room = giver_room,
    giver_kind = giver_kind,
    giver_name = room_name(world.rooms[giver_room]),
    story = story.id,
    title = story.title,
    target_kind = 'chest',
    target_room = chest_room,
    target_name = room_name(target),
    needs_item = story.needs_item,
    key_id = key_id(seed),
    key_label = story.key_label or 'Chest key',
    key_sprite = story.key_sprite or 'item_key_chest',
    state = 'offered',
    reward = story.reward or M.choose_reward(seed, story),
    chest = nil,
  }
  register_key(mission)
  return mission
end

function M.generate(world, seed)
  if world == nil or world.rooms == nil or #world.rooms == 0 then return nil end
  local placed = from_requirements(world, seed)
  if placed ~= nil then return placed end
  local dist = distances(world)
  local giver = choose_giver(world, seed, dist)
  if giver == nil then
    local room = world.rooms[world.start or 1]
    giver = { id = room.id, kind = kGivers[room.role] or 'farmer' }
    if dist[giver.id] == nil then
      local list = {}
      for id = 1, #world.rooms do if dist[id] ~= nil then list[#list + 1] = id end end
      giver.id = list[1] or room.id
    end
  end
  local target = choose_target(world, seed, giver.id, dist)
  if target == nil then
    target = { id = giver.id, room = world.rooms[giver.id] }
  end
  local story = M.choose_story(giver.kind, seed)
  local mission = {
    seed = seed,
    id = 'm1',
    giver_room = giver.id,
    giver_kind = giver.kind,
    giver_name = room_name(world.rooms[giver.id]),
    story = story.id,
    title = story.title,
    target_kind = 'chest',
    target_room = target.id,
    target_name = room_name(target.room),
    needs_item = story.needs_item,
    key_id = key_id(seed),
    key_label = story.key_label or 'Chest key',
    key_sprite = story.key_sprite or 'item_key_chest',
    state = 'offered',
    reward = M.choose_reward(seed, story),
    chest = nil,
  }
  register_key(mission)
  return mission
end

local function free_cell(E, r, c)
  local oy, ox, rw, rh = E.oy or 0, E.ox or 0, E.rw or 0, E.rh or 0
  if r == nil or c == nil or r < oy + 1 or r > oy + rh or c < ox + 1 or c > ox + rw then return nil end
  local idx = E.index_of(r, c)
  if idx == nil or E.floor_at[idx] == nil then return nil end
  if E.blocked ~= nil and E.blocked[idx] then return nil end
  if E.protected_cells ~= nil and E.protected_cells[idx] then return nil end
  if E.portal_at ~= nil and E.portal_at[idx] ~= nil then return nil end
  if E.landing ~= nil and E.landing[idx] then return nil end
  if E.cell_obj ~= nil and E.cell_obj[idx] ~= nil then return nil end
  if (E.cell_wall_se ~= nil and E.cell_wall_se[idx] ~= nil) or
     (E.cell_wall_sw ~= nil and E.cell_wall_sw[idx] ~= nil) then return nil end
  local combat = E.combat
  if combat ~= nil then
    if combat.at ~= nil and combat.at[idx] ~= nil then return nil end
    if combat.pickup_at ~= nil and combat.pickup_at[idx] ~= nil then return nil end
    if combat.item_at ~= nil and combat.item_at[idx] ~= nil then return nil end
  end
  return idx
end

function M.place_chest(E)
  if E == nil or E.rec == nil or E.cell_obj == nil then return false end
  local m = state.current
  if m == nil or m.target_kind ~= 'chest' or m.state == 'done' then return false end
  if E.rec.room ~= m.target_room then return false end
  local idx = nil
  if m.chest ~= nil then idx = free_cell(E, m.chest.r, m.chest.c) end
  if idx == nil then
    local cells = {}
    local oy, ox, rw, rh = E.oy or 0, E.ox or 0, E.rw or 0, E.rh or 0
    for r = oy + 1, oy + rh do
      for c = ox + 1, ox + rw do
        local at = free_cell(E, r, c)
        if at ~= nil then cells[#cells + 1] = { r = r, c = c, idx = at } end
      end
    end
    if #cells == 0 then return false end
    local pick = cells[(hash(m.seed, 59 + E.rec.room) % #cells) + 1]
    idx, m.chest = pick.idx, { r = pick.r, c = pick.c }
  else
    m.chest = { r = m.chest.r, c = m.chest.c }
  end
  E.cell_obj[idx] = 'chest'
  if E.combat ~= nil and E.combat.item_at ~= nil then E.combat.item_at[idx] = true end
  return true
end

local function active_mission()
  local m = state.current
  if m == nil then return nil end
  return m
end

local function kind_of(kind)
  if kind == 'monk_fat' or kind == 'monk_old' then return 'monk' end
  return kind
end

local function kind_of_variant(variant)
  local k = tostring(variant or ''):match('^npc_(.+)$') or tostring(variant or '')
  return kind_of(k)
end

-- **One of the people of the room keeps the mission** (31/12/2026): when a room holds several people of the giver's
-- kind, the one with the first seat (`uid`, the cell when there is none) is the giver and the others neither
-- offer the mission nor hand over the key.
local function person_key(e)
  if e.uid ~= nil and e.uid ~= '' then return tostring(e.uid) end
  return string.format('%06d,%06d', e.r or 0, e.c or 0)
end

local function is_giver(m, ctx, obj)
  if obj == nil then return true end
  local list = (ctx ~= nil and ctx.enemies) or nil
  if list == nil then return true end
  local pick = nil
  for i = 1, #list do
    local e = list[i]
    if e ~= nil and e.alive ~= false and e.variant ~= nil and kind_of_variant(e.variant) == m.giver_kind then
      if pick == nil or person_key(e) < person_key(pick) then pick = e end
    end
  end
  if pick == nil or pick == obj then return true end
  if pick.uid ~= nil and obj.uid ~= nil then return pick.uid == obj.uid end
  return pick.r == obj.r and pick.c == obj.c
end

function M.talks_at(kind, ctx, obj)
  local m = active_mission()
  if m == nil or ctx == nil or ctx.room_id == nil then return false end
  if ctx.room_id ~= m.giver_room or kind_of(kind) ~= m.giver_kind or m.state == 'done' then return false end
  return is_giver(m, ctx, obj)
end

-- **Whether the person has a mission to offer right now** (26/12/2026, the owner: *«una altra bombolla de text per
-- indicar els NPC que tenen una missió que oferir al jugador»*): the offer stands until the knight takes the key, and
-- it is the sign of `?` over the giver and not the `!` of any word (`enemy.bubble_symbol`).
function M.offers_at(kind, ctx, obj)
  local m = active_mission()
  if m == nil or ctx == nil or ctx.room_id == nil then return false end
  if not (m.state == 'offered' and ctx.room_id == m.giver_room and kind_of(kind) == m.giver_kind) then
    return false
  end
  return is_giver(m, ctx, obj)
end

-- **The words of a mission carry variables** (26/12/2026, the owner: *«els textos han de tenir variables, per poder
-- canviar aquests detalls»*): `{room}` is the name of the room of the chest, `{giver}` the trade of who hands the key
-- and `{name}` the name of the person spoken to, filled by `kin.fill` without letting a brace reach the glass.
local function key_message(m)
  return 'The key opens the chest in the {room}.'
end

local function fill(text, m, obj)
  return kKin.fill(text, obj, { room = m.target_name, giver = tostring(m.giver_kind):gsub('_', ' ') })
end

function M.option(kind, ctx, obj)
  local m = active_mission()
  if m == nil or ctx == nil or ctx.room_id == nil then return nil end
  if ctx.room_id ~= m.giver_room or kind_of(kind) ~= m.giver_kind or m.state == 'done' or
     not is_giver(m, ctx, obj) then return nil end
  local story = kStoryById[m.story]
  local needs = m.needs_item
  local paid = m.state == 'given'
  local has_needs = paid or needs == nil or kItems.count(needs) > 0
  local has_key = kItems.count(m.key_id) > 0
  if m.state == 'offered' or (m.state == 'given' and not has_key) then
    -- **The good the giver takes frees its own slot**: a full drawer still makes the exchange (31/12/2026).
    local takes_needs = (not paid) and needs ~= nil and kItems.count(needs) > 0
    local can_give = has_needs and (takes_needs or kItems.space() > 0)
    local text
    if not has_needs then
      text = string.format('Bring me %s first.', kItems.label(needs))
      if story ~= nil and story.ask ~= nil and m.needs_item == story.needs_item then
        text = text .. ' ' .. story.ask
      end
    elseif can_give then
      text = string.format('Take this key. %s', key_message(m))
      if story ~= nil and story.give ~= nil then text = text .. ' ' .. story.give end
    else
      text = 'Your drawer is full. Make room and come back for the key.'
    end
    return {
      label = has_key and 'Ask for the key again' or 'Ask for the chest key',
      mission_give = can_give and m.id or nil,
      next = { text = fill(text, m, obj), options = { { label = 'Farewell' } } },
    }
  end
  local text = key_message(m)
  if story ~= nil and story.remind ~= nil then text = text .. ' ' .. story.remind end
  return {
    label = 'Ask about the task',
    next = { text = fill(text, m, obj), options = { { label = 'Farewell' } } },
  }
end

function M.give(id, obj)
  local m = active_mission()
  if m == nil or m.id ~= id then return false, 'There is nothing to give.' end
  local has_key = kItems.count(m.key_id) > 0
  if m.state ~= 'offered' and not (m.state == 'given' and not has_key) then
    return false, 'There is nothing more to give.'
  end
  local paid = m.state == 'given'
  if not paid and m.needs_item ~= nil and kItems.count(m.needs_item) == 0 then
    return false, string.format('Bring me %s first.', kItems.label(m.needs_item))
  end
  local taken = nil
  if not paid and m.needs_item ~= nil then
    taken = kItems.take(m.needs_item) and m.needs_item or nil
  end
  local ok, said = kItems.give(m.key_id)
  if not ok then
    if taken ~= nil then kItems.give(taken) end
    return false, said
  end
  m.state = 'given'
  -- **The diary keeps the milestone** (26/12/2026): the key of a chest changes hands once, and the page of the day
  -- says whose chest it opens.
  kDiary.note(string.format('You were given the key of the chest of the %s.', m.target_name), 'key:' .. tostring(m.key_id))
  local story = kStoryById[m.story]
  local out = string.format('Take this key. %s', key_message(m))
  if story ~= nil and story.give ~= nil then out = out .. ' ' .. story.give end
  return true, fill(out, m, obj)
end

function M.tick(ctx)
  local m = active_mission()
  if m == nil or m.target_kind ~= 'chest' or m.state == 'done' then return false end
  if ctx == nil or ctx.room_id ~= m.target_room or m.chest == nil then return false end
  if ctx.player_r ~= m.chest.r or ctx.player_c ~= m.chest.c then
    state.on_chest = nil
    return false
  end
  local idx = ctx.index_of(ctx.player_r, ctx.player_c)
  local at = tostring(ctx.room_id) .. ':' .. tostring(idx)
  if state.on_chest == at then return false end
  state.on_chest = at
  if ctx.cell_obj == nil or ctx.cell_obj[idx] == nil then return false end
  local story = kStoryById[m.story]
  if kItems.count(m.key_id) == 0 then
    return true, (story ~= nil and story.locked) or 'The chest is locked. You need its key.'
  end
  local reward = m.reward or { kind = 'coins', amount = 10 }
  -- **The key leaves the drawer first**: its slot is the one the reward takes, so a full drawer still opens.
  if not kItems.take(m.key_id) then return false end
  local said
  if reward.kind == 'item' then
    local ok, why = kItems.give(reward.id)
    if not ok then
      kItems.give(m.key_id)
      return true, why
    end
    said = string.format('The chest opens. You find %s.', kItems.label(reward.id))
  else
    local amount = math.max(1, math.floor(tonumber(reward.amount) or 10))
    kItems.add_coins(amount)
    said = string.format('The chest opens. You find %d coins.', amount)
  end
  if story ~= nil and story.open ~= nil then said = said .. ' ' .. story.open end
  said = fill(said, m, nil)
  -- **And the chest of the mission in the page of the day**: what it held and where it was found.
  kDiary.note(string.format('You opened the chest of the %s: %s.', m.target_name, said:gsub('^The chest opens%. You find ', '')), 'chest:' .. tostring(m.key_id))
  ctx.cell_obj[idx] = nil
  m.state = 'done'
  m.chest = nil
  if ctx.combat ~= nil then
    if ctx.combat.item_at ~= nil then ctx.combat.item_at[idx] = nil end
    ctx.combat.build_serial = (ctx.combat.build_serial or 0) + 1
  end
  return true, said
end

local function apply_saved(m, saved)
  if saved == nil then return m end
  if saved.state == 'offered' or saved.state == 'given' or saved.state == 'done' then
    m.state = saved.state
  end
  if saved.chest ~= nil then m.chest = saved.chest end
  return m
end

function M.enter_world(world, seed, layer)
  if layer ~= 'surface' or world == nil or seed == nil then
    state.current = nil
    return nil
  end
  local m = state.missions[seed]
  if m == nil then
    m = M.generate(world, seed)
    if m == nil then return nil end
    apply_saved(m, state.saved[seed])
    state.saved[seed] = nil
    state.missions[seed] = m
  end
  register_key(m)
  state.current = m
  return m
end

-- **The key carried down to the catacombs still names its chest** (26/12/2026): the save only keeps the seed,
-- so the world of the surface is asked for the mission and the key is registered with the room again.
function M.restore_key(world, seed)
  if world == nil or seed == nil or state.missions[seed] ~= nil then return nil end
  local saved = state.saved[seed]
  if saved == nil then return nil end
  local m = M.generate(world, seed)
  if m == nil then return nil end
  apply_saved(m, saved)
  state.saved[seed] = nil
  state.missions[seed] = m
  register_key(m)
  return m
end

function M.current()
  return state.current
end

-- **The item the giver asks for waits in its own room**: the floor pickup of the giver's room is that item,
-- so the player does not have to search a whole dungeon for the one story good that cannot be bought. Once the
-- story has taken it (`given`) the room lies no more of them: the good changed hands and a second one is a gift.
function M.item_for_room(room_id)
  local m = state.current
  if m == nil or m.state ~= 'offered' or room_id == nil then return nil end
  if m.needs_item ~= nil and m.giver_room == room_id then return m.needs_item end
  return nil
end

function M.counts(seed)
  local m = state.missions[seed]
  if m == nil then return 0, 0 end
  return (m.state == 'done') and 1 or 0, 1
end

-- **The missions of the run**, oldest seed first, for the book of the diary (30/12/2026, the owner: *«Crea sección
-- nueva al diario, la lista de misiones (marcadas como completadas o no), el pas actual i els passos que queden
-- para completarla»*): the records the run carries and, while a seed has only its saved state, that too, so the list
-- counts the mission the save knows before its room is built.
function M.list()
  local seeds, out = {}, {}
  for seed in pairs(state.missions) do seeds[#seeds + 1] = seed end
  for seed in pairs(state.saved) do
    if state.missions[seed] == nil then seeds[#seeds + 1] = seed end
  end
  table.sort(seeds)
  for i = 1, #seeds do
    local m = state.missions[seeds[i]]
    if m ~= nil then
      out[#out + 1] = m
    else
      out[#out + 1] = { seed = seeds[i], state = state.saved[seeds[i]].state or 'offered' }
    end
  end
  return out
end

-- **The steps of a mission, in the order they are walked**: the good the giver asks for, the key out of his hand,
-- the chest of its room and the lock of it. `done` says which ones are walked, so the first one that is not is the
-- step the knight is on and the ones after it are what is left to do.
function M.steps(m)
  local out = {}
  if m == nil or m.title == nil then return out end
  local giver = tostring(m.giver_kind or 'giver'):gsub('_', ' ')
  local given = m.state == 'given' or m.state == 'done'
  local done = m.state == 'done'
  local key = tostring(m.key_label or 'key')
  if m.needs_item ~= nil then
    out[#out + 1] = { text = string.format('Bring the %s to the %s.', kItems.label(m.needs_item), giver),
                      done = given }
  end
  out[#out + 1] = { text = string.format('Ask the %s for the %s.', giver, key), done = given }
  out[#out + 1] = { text = string.format('Find the chest in the %s.', tostring(m.target_name or 'hall')), done = done }
  out[#out + 1] = { text = string.format('Open the chest with the %s.', key), done = done }
  return out
end

function M.load_save(v)
  state.missions, state.saved, state.current, state.on_chest = {}, {}, nil, nil
  if v == nil then return end
  for seed, status, r, c in tostring(v.missions or ''):gmatch('(%d+):([a-z]+):(%d+),(%d+)') do
    local number = tonumber(seed)
    local rr, cc = tonumber(r), tonumber(c)
    if number ~= nil and rr ~= nil and cc ~= nil then
      register_key_id(key_id(number))
      state.saved[number] = {
        state = status,
        chest = (rr > 0 or cc > 0) and { r = rr, c = cc } or nil,
      }
    end
  end
end

function M.save_line()
  local seeds, seen = {}, {}
  local function add(list)
    for seed in pairs(list) do
      if not seen[seed] then seen[seed] = true; seeds[#seeds + 1] = seed end
    end
  end
  add(state.missions)
  add(state.saved)
  table.sort(seeds)
  local rows = {}
  for i = 1, #seeds do
    local seed = seeds[i]
    local r, c = 0, 0
    local m = state.missions[seed]
    local status = 'offered'
    if m ~= nil then
      status = m.state or 'offered'
      if m.chest ~= nil then r, c = m.chest.r, m.chest.c end
    else
      local s = state.saved[seed]
      status = s.state or 'offered'
      if s.chest ~= nil then r, c = s.chest.r, s.chest.c end
    end
    rows[#rows + 1] = string.format('%d:%s:%d,%d', seed, status, r, c)
  end
  return 'missions=' .. table.concat(rows, ';')
end

function M.new_run()
  state.missions, state.saved, state.current, state.on_chest = {}, {}, nil, nil
end

return M
