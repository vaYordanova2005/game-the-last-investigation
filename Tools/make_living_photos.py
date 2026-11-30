"""
Bakes the living room's photograph in the white standing frame (Poly Haven's standing_picture_frame_02)
from the user's own picture, into Art/Source/Textures:

    living_photo_white   the girl's birthday party (made by the user in Google Flow), laid out on the
                         frame's artwork UVs so it can replace the shipped beach print (slot 0).
    living_photo_award   the man with his award (made by the user in Google Flow), on the artwork UVs
                         of standing_picture_frame_01 (slot 1), for the living room's upright frame only;
                         the kitchen and the nursery have their own below.
    kitchen_photo_baking the woman and the girl kneading dough (made by the user in Google Flow), on the
                         same frame's artwork UVs, for the kitchen's frame on the range shelf.
    nursery_photo_party  the girl's birthday in the garden with her friends (made by the user in Google
                         Flow), on the same UVs, for the frame on her nightstand.
    living_photo_oval    a street and a pagoda at sunset (PicElysium, Pixabay; Art/CREDITS.md), on the
                         artwork UVs of hanging_picture_frame_03, the oval over the living room commode.
    stair_family_portrait the three of them on a porch (made by the user in Google Flow), on the canvas
                         UVs of fancy_picture_frame_02, the family portrait on the stair landing (the
                         living room's copy of that frame keeps its canal).
    maid_photo           the man and the old housekeeper (made by the user in Google Flow), on the artwork
                         UVs of hanging_picture_frame_01 (the same as standing_picture_frame_01's),
                         turned a quarter for the frame stood on its side on the maid's room shelf.
    stair_fallen_photo   the man at a meeting (made by the user in Google Flow), the same way, for the
                         frame fallen face up on the stair landing.
    corridor_photo       friends at a table in the woods (made by the user in Google Flow), the same way,
                         for the corridor's biggest frame, hung on its side.

The artwork slot's UVs, read off the FBX in Blender: U 0.143..0.861, V 0.005..0.995 (the whole height),
i.e. a portrait 0.725 wide to high. The picture is cropped to that and the rest of the sheet repeats
its edges, so nothing shows a seam if the UVs bleed.

Run: python Tools/make_living_photos.py, then
     build_art.py -ArtStage=surfaces "-ArtOnly=living_photo_white"
"""

import os

import numpy as np
from PIL import Image

from make_library_art import save_set, to_u8

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
PHOTOS = os.path.join(ROOT, "Art", "Source", "Reference", "Photos")
SIZE = 2048

# standing_picture_frame_02's artwork slot, in UV.
ART_U = (0.143, 0.861)
ART_V = (0.005, 0.995)

BIRTHDAY_PARTY_SOURCE = os.path.join(PHOTOS, "birthday_party.png")
# Crop of the source (x, y, w, h) at the slot's 0.725: the girl over her cake and the friend beside her.
BIRTHDAY_PARTY_CROP = (350, 0, 441, 608)


# standing_picture_frame_01's artwork slot (slot 1), in UV: a portrait 0.671 wide to high.
ART_U_01 = (0.1645, 0.8355)
ART_V_01 = (0.002, 0.998)

AWARD_SOURCE = os.path.join(PHOTOS, "man_award.png")
# Crop of the source (x, y, w, h) at the slot's 0.671: the man at the lectern with his award.
AWARD_CROP = (73, 0, 404, 602)


BAKING_SOURCE = os.path.join(PHOTOS, "baking_kitchen.png")
# Crop of the source (x, y, w, h) at standing_picture_frame_01's 0.671: both faces over the dough.
BAKING_CROP = (225, 0, 409, 609)


GARDEN_PARTY_SOURCE = os.path.join(PHOTOS, "birthday_garden_party.png")
# Crop of the source (x, y, w, h) at standing_picture_frame_01's 0.671: the girl over her cake.
GARDEN_PARTY_CROP = (207, 0, 376, 561)


# hanging_picture_frame_03's artwork slot (slot 1, the oval), in UV: 0.72 wide to high.
ART_U_03 = (0.1436, 0.8566)
ART_V_03 = (0.003, 0.994)

PAGODA_SOURCE = os.path.join(PHOTOS, "pagoda_street.png")
# Crop of the source (x, y, w, h) at the oval's 0.72: the pagoda at the end of the wet street.
PAGODA_CROP = (103, 0, 353, 491)


# fancy_picture_frame_02's canvas slot (slot 1), as rows of the image (Blender's V 0.045..0.949
# flipped): 0.785 wide to high, as the canvas is (39.2 x 50 cm).
ART_U_GILT = (0.1452, 0.8545)
ART_V_GILT = (0.051, 0.955)

FAMILY_PORCH_SOURCE = os.path.join(PHOTOS, "family_porch.png")
# Crop of the source (x, y, w, h) at the canvas's 0.785: the three of them on the porch.
FAMILY_PORCH_CROP = (333, 0, 474, 604)


MAID_SOURCE = os.path.join(PHOTOS, "man_and_maid.png")
# Crop of the source (x, y, w, h), landscape at 1 / 0.671: the man and the old housekeeper. The maid's
# room stands its frame on its side (pitch 90, RoomDressingActor.cpp), which turns the picture a
# quarter turn anticlockwise as seen, so it is baked a quarter turn clockwise.
MAID_CROP = (0, 0, 846, 568)


MEETING_SOURCE = os.path.join(PHOTOS, "man_meeting.png")
# Crop of the source (x, y, w, h), landscape at 1 / 0.671: the man at the head of the meeting. Baked a
# quarter turn round like the maid's, for the frame lying face up on the stair landing.
MEETING_CROP = (5, 0, 905, 607)


FRIENDS_SOURCE = os.path.join(PHOTOS, "friends_table.png")
# Crop of the source (x, y, w, h), landscape at 1 / 0.671: the four of them at the table. Baked a
# quarter turn round, for the corridor's biggest portrait hung on its side (CorridorActor.cpp).
FRIENDS_CROP = (4, 0, 779, 523)


def bake_on_slot(name, source, crop, art_u, art_v, quarter_turn=False):
    x, y, w, h = crop
    x0, x1 = int(art_u[0] * SIZE), int(art_u[1] * SIZE)
    y0, y1 = int(art_v[0] * SIZE), int(art_v[1] * SIZE)
    img = Image.open(source).convert("RGB").crop((x, y, x + w, y + h))
    if quarter_turn:
        img = img.transpose(Image.Transpose.ROTATE_270)
    img = img.resize((x1 - x0, y1 - y0), Image.LANCZOS)
    rgb = np.asarray(img, dtype=np.float32) / 255.0
    # A colour print gone a little warm and flat with the years.
    rgb = rgb * np.array([1.03, 0.97, 0.88]) * 0.9 + 0.04
    sheet = np.pad(rgb, ((y0, SIZE - y1), (x0, SIZE - x1), (0, 0)), mode="edge")
    save_set(name, np.clip(sheet, 0, 1), rough=0.45)


def main():
    bake_on_slot("living_photo_white", BIRTHDAY_PARTY_SOURCE, BIRTHDAY_PARTY_CROP, ART_U, ART_V)
    bake_on_slot("living_photo_award", AWARD_SOURCE, AWARD_CROP, ART_U_01, ART_V_01)
    bake_on_slot("kitchen_photo_baking", BAKING_SOURCE, BAKING_CROP, ART_U_01, ART_V_01)
    bake_on_slot("nursery_photo_party", GARDEN_PARTY_SOURCE, GARDEN_PARTY_CROP, ART_U_01, ART_V_01)
    bake_on_slot("living_photo_oval", PAGODA_SOURCE, PAGODA_CROP, ART_U_03, ART_V_03)
    bake_on_slot("stair_family_portrait", FAMILY_PORCH_SOURCE, FAMILY_PORCH_CROP, ART_U_GILT, ART_V_GILT)
    bake_on_slot("maid_photo", MAID_SOURCE, MAID_CROP, ART_U_01, ART_V_01, quarter_turn=True)
    bake_on_slot("stair_fallen_photo", MEETING_SOURCE, MEETING_CROP, ART_U_01, ART_V_01, quarter_turn=True)
    bake_on_slot("corridor_photo", FRIENDS_SOURCE, FRIENDS_CROP, ART_U_01, ART_V_01, quarter_turn=True)
    print("Wrote corridor_photo, stair_fallen_photo, maid_photo, living_photo_white, living_photo_award, kitchen_photo_baking, nursery_photo_party, living_photo_oval, "
          "stair_family_portrait")


if __name__ == "__main__":
    main()
