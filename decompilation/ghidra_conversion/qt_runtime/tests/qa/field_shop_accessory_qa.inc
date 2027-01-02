field_scene.set_field_funds_for_dump(1000U);
const auto firearm_phase_before_accessory =
    field_scene.active_runner_record().inventory_phase_bytes[purchase_slot];
const auto funds_before_accessory = field_scene.field_funds_for_dump();
const auto smartgun_flag = shadowrun::ghidra_conversion::weapon_accessory_flag(
    shadowrun::ghidra_conversion::UsWeaponAccessory::smartgun_system);
if ((firearm_phase_before_accessory & smartgun_flag) != 0U ||
    !funds_before_accessory.has_value()) {
    std::cerr << "field Ares shop QA: purchased firearm was "
                 "not ready for a Smartgun attachment\n";
    return 3;
}
press_field_input(0x01U); // Return to service categories.
for (int step = 0; step < 3; ++step) {
    press_field_input(0x08U); // Reach weapon accessories.
}
if (field_scene.shop_menu_group() != ShopActionGroup::source_action_3 ||
    field_scene.shop_menu_offers_active() ||
    field_scene.shop_menu_cursor() != 3U) {
    std::cerr << "field Ares shop QA: accessory category did not open\n";
    return 3;
}
press_field_input(0x40U); // Select the category.
press_field_input(0x02U); // Open accessory stock.
if (field_scene.shop_menu_group() != ShopActionGroup::source_action_3 ||
    !field_scene.shop_menu_offers_active() ||
    field_scene.shop_menu_cursor() != 0U) {
    std::cerr << "field Ares shop QA: Smartgun stock did not open\n";
    return 3;
}
press_field_input(0x40U); // Select Smartgun.
while (field_scene.shop_menu_cursor() < purchase_slot) {
    press_field_input(0x08U);
}
if (field_scene.shop_menu_group() != ShopActionGroup::source_action_4 ||
    !field_scene.shop_menu_offers_active() ||
    field_scene.shop_menu_cursor() != purchase_slot) {
    std::cerr << "field Ares shop QA: firearm selector missed the purchase\n";
    return 3;
}
press_field_input(0x40U); // Attach Smartgun to the firearm.
const auto accessory_applied = render_shop_scene();
if (field_scene.shop_menu_group() != ShopActionGroup::source_action_3 ||
    field_scene.active_runner_record().inventory_item_codes[purchase_slot] !=
        7U ||
    field_scene.active_runner_record().inventory_phase_bytes[purchase_slot] !=
        static_cast<std::uint8_t>(firearm_phase_before_accessory | smartgun_flag) ||
    field_scene.field_funds_for_dump() != *funds_before_accessory - 800U ||
    !save_scene("shop-accessory-applied/actual.bmp", accessory_applied)) {
    std::cerr << "field Ares shop QA: Smartgun was not attached/charged\n";
    return 3;
}
