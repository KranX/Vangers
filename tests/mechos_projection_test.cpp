#include "global.h"

#include "3d/3dobject.h"
#include "terra/vmap.h"
#include "test_check.h"

#include <cmath>
#include <cstdlib>
#include <iostream>

extern double correction_tau;

namespace {
using test::fatal::check;

void set_view(int width, int height, int turn, int slope) {
	ScreenCX = width / 2;
	ScreenCY = height / 2;
	TurnSecX = 800;
	ScaleMapInvFlt = double(width) / TurnSecX;
	ViewZ = focus * TurnSecX / width;
	TurnAngle = turn;
	SlopeAngle = slope;
	DepthShow = slope != 0;
	const double turn_rad = GTOR(turn);
	const double slope_rad = GTOR(slope);
	cosTurnFlt = std::cos(turn_rad) * ScaleMapInvFlt;
	sinTurnFlt = std::sin(turn_rad) * ScaleMapInvFlt;
	A_g2s = DBM(turn_rad, Z_AXIS);
	if (DepthShow)
		A_g2s = DBM(slope_rad, X_AXIS) * A_g2s;
	A_g2sZ = A_g2s * DBM(1, 1, -1, DIAGONAL);
}

void init_mechos(Object &car) {
	car.interpolation_on = 0;
	car.xmax = car.ymax = car.zmax = car.rmax = 64;
	// The height offset is near a half pixel at 1920 with slope -Pi/6.
	car.zmin = 34;
	car.scale_real = car.scale_size = 0.31;
	car.scale_max = 1;
}

void check_tracking(int dx, int dy) {
	Object car;
	init_mechos(car);
	car.active = 1;
	constexpr int height = 64;
	const DBV delta = A_g2s * DBV(dx, dy, 0);
	const double zoom = DepthShow ? focus_flt / (ViewZ + delta.z) : ScaleMapInvFlt;
	const double size = car.scale_size * focus_flt / (focus_flt + delta.z - height / 2);
	const DBV projected = (A_g2s * DBV(dx, dy, -car.zmin * size)) * zoom;
	const int expected_x = ScreenCX + round(projected.x);
	const int expected_y = ScreenCY + round(projected.y);

	// Cross both seams in opposite directions, including exact half-world-pixel ties.
	for (int tick = -128; tick <= 128; ++tick) {
		const double x = tick / 32.0;
		const double y = -3 * tick / 64.0;
		car.R = DBV(x, y, height);
		car.update_coord();
		const Vector previous = car.R_prev;
		// ActionDispatcher follows R_curr, applies inertia/shake, then reprojects the driver.
		ViewX = XCYCL(car.R_curr.x - dx);
		ViewY = YCYCL(car.R_curr.y - dy);
		car.update_coord(1);

		if (car.R_scr.x != expected_x || car.R_scr.y != expected_y) {
			std::cerr << "zoom=" << ScaleMapInvFlt << " turn=" << TurnAngle
					  << " slope=" << SlopeAngle << " offset=(" << dx << ", " << dy
					  << ") tick=" << tick << ": expected (" << expected_x << ", " << expected_y
					  << "), got (" << car.R_scr.x << ", " << car.R_scr.y << ")\n";
			std::exit(1);
		}
		check(car.R_prev == previous, "Camera correction changed movement history");
		const DBV wrapped(x < 0 ? x + map_size_x : x, y < 0 ? y + map_size_y : y, height);
		check(car.R == wrapped && car.R_curr == Vector(wrapped), "Changed physics position");
		const DBV relative(
			getDistX(wrapped.x, double(ViewX)), getDistY(wrapped.y, double(ViewY)), 0
		);
		const double depth = (A_g2s * relative).z;
		const double real_size = car.scale_size * focus_flt / (focus_flt + depth - height / 2);
		check(fabs(car.scale_real - real_size) < 1e-12, "Changed collision scale");
		check(fabs(car.scale - size * ScaleMapInvFlt) < 1e-12, "Mechos screen scale jitter");
	}
}

void check_other_objects() {
	set_view(1280, 800, 0, 0);
	ViewX = ViewY = 0;
	Object other;
	init_mechos(other);
	other.R = DBV(0.375, map_size_y - 0.375, 64);
	other.update_coord();
	check(other.R_scr.x == ScreenCX + 1 && other.R_scr.y == ScreenCY - 1, "Snapped another object");

	other.interpolation_on = 1;
	other.dQ_corr = Quaternion(1, 0, 0, 0);
	correction_tau = 0.5;
	for (int correction : {0, 1}) {
		other.dR_corr = DBV(-0.75, 0.75, 0);
		other.update_coord(correction);
		check(other.R_scr.x == ScreenCX - 1 && other.R_scr.y == ScreenCY + 1, "Lost interpolation");
		check(other.dR_corr == DBV(-0.375, 0.375, 0), "Changed network correction decay");
	}
}
} // namespace

int main() {
	map_size_y = V_SIZE = 1 << 14;
	clip_mask_y = map_size_y - 1;
	constexpr int resolutions[][2] = {{1280, 800}, {1920, 1080}, {800, 600}};
	for (const auto &[width, height] : resolutions) {
		for (int turn : {0, Pi / 4}) {
			for (int slope : {0, -Pi / 6}) {
				set_view(width, height, turn, slope);
				check_tracking(0, 0);
				check_tracking(11, -7);
				check_tracking(-1, 2);
			}
		}
	}
	check_other_objects();
}
