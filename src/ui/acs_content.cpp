#include "acs_content.h"

#include "global.h"

#include "actint/aci_scr.h"
#include "settings/text_encoding.h"

#include <cstring>
#include <map>
#include <memory>
#include <set>
#include <utility>

namespace vangers::ui {
namespace {

using vangers::settings::utf8_to_cp866;

constexpr int kFirstAssetId = 20000;

std::string widget_error(const script::UiWidgetModel &widget, const std::string &message) {
	return "ACS widget '" + widget.id + "': " + message;
}

bool set_error(std::string *error, std::string message) {
	if (error != nullptr) {
		*error = std::move(message);
	}
	return false;
}

aciScreenResourceBMO *make_build_background(int id, int x, int y, int w, int h) {
	auto *resource = new aciScreenResourceBMO;
	resource->ID = id;
	resource->flags = ACS_BUILD_RESOURCE;
	resource->OffsX = x;
	resource->OffsY = y;
	resource->SizeX = w;
	resource->SizeY = h;
	return resource;
}

int resource_type_for_path(const std::string &path) {
	const auto dot = path.find_last_of('.');
	if (dot == std::string::npos) {
		return ACS_BMO;
	}
	std::string extension = path.substr(dot);
	for (char &ch : extension) {
		if (ch >= 'A' && ch <= 'Z') {
			ch = static_cast<char>(ch - 'A' + 'a');
		}
	}
	if (extension == ".bmp") {
		return ACS_BMP;
	}
	if (extension == ".bml") {
		return ACS_BML;
	}
	if (extension == ".xbm") {
		return ACS_XBM;
	}
	return ACS_BMO;
}

aciScreenResource *find_asset(
	aciScreen *screen,
	std::map<std::string, aciScreenResource *> &assets,
	const std::string &path,
	int type,
	int *next_asset_id,
	int preferred_id = 0
) {
	if (path.empty()) {
		return nullptr;
	}
	const auto found = assets.find(path);
	if (found != assets.end()) {
		return found->second;
	}
	aciScreenResource *resource = acsAllocResource(type);
	if (resource == nullptr) {
		return nullptr;
	}
	resource->ID = preferred_id > 0 ? preferred_id : (*next_asset_id)++;
	std::unique_ptr<char[]> name(new char[path.size() + 1]);
	std::memcpy(name.get(), path.c_str(), path.size() + 1);
	resource->set_name(name.get());
	resource->load();
	screen->AddResource(resource);
	assets[path] = resource;
	return resource;
}

} // namespace

bool BuildAcsScreen(
	const script::UiScreenModel &model,
	aciScreen **screen,
	std::string *error
) {
	if (screen == nullptr) {
		return false;
	}
	*screen = nullptr;

	auto built = std::make_unique<aciScreen>();
	built->ID = model.acs_screen_id;

	std::map<std::string, aciScreenResource *> assets;
	int next_asset_id = kFirstAssetId;
	std::set<int> object_ids;

	if (!model.acs_background.empty()) {
		aciScreenResource *background = find_asset(
			built.get(),
			assets,
			model.acs_background,
			resource_type_for_path(model.acs_background),
			&next_asset_id,
			model.acs_background_id
		);
		if (background == nullptr) {
			return set_error(error, "cannot load ACS background: " + model.acs_background);
		}
		built->backResID = background->ID;
		built->backRes = background;
	}

	for (const script::UiWidgetModel &widget : model.widgets) {
		const bool is_input = widget.kind == "acs_input";
		const bool is_scroller = widget.kind == "acs_scroller";
		const bool is_base = widget.kind == "acs_base";
		if (!is_input && !is_scroller && !is_base) {
			continue;
		}
		if (widget.acs_id <= 0) {
			return set_error(error, widget_error(widget, "acs_id is missing"));
		}
		if (!object_ids.insert(widget.acs_id).second) {
			return set_error(error, widget_error(widget, "duplicate acs_id"));
		}

		aciScreenObject *object = nullptr;
		if (is_input) {
			auto *field = new aciScreenInputField;
			field->ID = widget.acs_id;
			field->PosX = widget.x;
			field->PosY = widget.y;
			field->SizeX = widget.w;
			field->SizeY = widget.h;
			field->font = widget.acs_font;
			field->MaxStrLen = widget.acs_string_len;
			field->Space = widget.acs_space;
			field->Color0 = widget.acs_colors[0];
			field->Color1 = widget.acs_colors[1];
			field->Color2 = widget.acs_colors[2];
			field->Color = field->Color0;
			if (widget.acs_iscreen_font) {
				field->flags |= ACS_ISCREEN_FONT;
			}
			if (widget.acs_align == "center") {
				field->flags |= ACS_ALIGN_CENTER;
			}
			field->alloc_str();
			if (field->string == nullptr) {
				acsFreeObject(field);
				return set_error(error, widget_error(widget, "cannot allocate input string"));
			}
			const std::string text = utf8_to_cp866(
				widget.label.empty() ? std::string("OFF") : widget.label
			);
			std::strncpy(field->string, text.c_str(), static_cast<std::size_t>(field->MaxStrLen));
			field->string[field->MaxStrLen] = '\0';

			auto *background = make_build_background(
				widget.acs_id, widget.x, widget.y, widget.w, widget.h
			);
			background->flags |= ACS_NO_FLUSH;
			built->AddResource(background);
			field->ResID = background->ID;
			field->resPtr = background;
			object = field;
		} else if (is_scroller) {
			auto *scroller = new aciScreenScroller;
			scroller->ID = widget.acs_id;
			scroller->PosX = widget.x;
			scroller->PosY = widget.y;
			scroller->SizeX = widget.w;
			scroller->SizeY = widget.h;
			scroller->MaxValue = widget.max_value;
			scroller->Color = widget.acs_colors[0];
			scroller->BackColor = widget.acs_colors[1];
			scroller->ActiveSX = widget.acs_active_w;
			scroller->ActiveSY = widget.acs_active_h;
			if (widget.acs_background) {
				scroller->flags |= ACS_BACK_RES;
			}

			aciScreenResource *thumb = find_asset(
				built.get(), assets, widget.acs_resource, ACS_BMP, &next_asset_id
			);
			if (thumb == nullptr) {
				acsFreeObject(scroller);
				return set_error(
					error, widget_error(widget, "cannot load scroller resource: " + widget.acs_resource)
				);
			}
			scroller->ScrResID = thumb->ID;
			scroller->ScrRes = thumb;
			const auto *thumb_bmp = static_cast<const aciScreenResourceBMP *>(thumb);
			scroller->ScrResSX = thumb_bmp->SizeX;
			scroller->ScrResSY = thumb_bmp->SizeY;

			if (!widget.acs_secondary_resource.empty()) {
				aciScreenResource *secondary = find_asset(
					built.get(),
					assets,
					widget.acs_secondary_resource,
					ACS_BMP,
					&next_asset_id
				);
				if (secondary == nullptr) {
					acsFreeObject(scroller);
					return set_error(
						error,
						widget_error(
							widget,
							"cannot load scroller resource: " + widget.acs_secondary_resource
						)
					);
				}
				scroller->sResID = secondary->ID;
				scroller->sRes = secondary;
				const auto *secondary_bmp =
					static_cast<const aciScreenResourceBMP *>(secondary);
				scroller->sResSX = secondary_bmp->SizeX;
				scroller->sResSY = secondary_bmp->SizeY;
			}

			auto *background = make_build_background(
				widget.acs_id, widget.x, widget.y, widget.w, widget.h
			);
			background->flags |= ACS_NO_FLUSH;
			built->AddResource(background);
			scroller->ResID = background->ID;
			scroller->resPtr = background;
			object = scroller;
		} else {
			auto *base = new aciScreenObject;
			base->ID = widget.acs_id;
			base->PosX = widget.x;
			base->PosY = widget.y;
			base->SizeX = widget.w;
			base->SizeY = widget.h;
			aciScreenResource *resource = find_asset(
				built.get(),
				assets,
				widget.acs_resource,
				resource_type_for_path(widget.acs_resource),
				&next_asset_id,
				widget.acs_id
			);
			if (resource == nullptr) {
				acsFreeObject(base);
				return set_error(
					error, widget_error(widget, "cannot load base resource: " + widget.acs_resource)
				);
			}
			base->ResID = resource->ID;
			base->resPtr = resource;
			resource->flags |= ACS_NO_FLUSH;
			object = base;
		}

		object->activeSeq = nullptr;
		if (widget.kind == "acs_base" && widget.acs_sequence > 0) {
			auto *sequence = new aciScreenFrameSequence;
			sequence->ID = widget.acs_sequence;
			sequence->ResourceID = object->ResID;
			sequence->StartFrame = widget.acs_frame_start;
			sequence->EndFrame = widget.acs_frame_end;
			sequence->CurFrame =
				widget.acs_frame_start >= 0 ? widget.acs_frame_start : 0;
			sequence->FrameDelta = widget.acs_frame_delta;
			object->AddSeq(sequence);
		}
		built->AddObject(object);
	}

	*screen = built.release();
	return true;
}

void FreeAcsScreen(aciScreen *screen) {
	delete screen;
}

} // namespace vangers::ui
