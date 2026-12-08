libtommath = {}

function libtommath:include(includes)
	if includes:handle(self:name()) then
		includedirs {
			path.join(ThirdPartyFolder(), "libtommath")
		}
	end
end

function libtommath:link(links)
	links:add(self:name())
end

function libtommath:use()
	
end

function libtommath:name()
	return "libtommath"
end

function libtommath:project()
	local folder = ThirdPartyFolder()
	local includes = Includes:create()

	project(self:name())
        targetdir(TargetDirectoryLib)
		location "%{wks.location}/thirdparty/%{prj.name}"
		kind "StaticLib"
		language "C"

		filter "configurations:Debug"
			-- libtommath requires dead code elimination to work
			optimize "On"
		filter {}
		
		-- Only the sources required by libtomcrypt (LTM_DESC math descriptor, RSA verify) and their transitive dependencies.
		-- Everything else in libtommath is intentionally not compiled.
		local sources = {
			"mp_2expt.c",
			"mp_abs.c",
			"mp_add.c",
			"mp_add_d.c",
			"mp_addmod.c",
			"mp_clamp.c",
			"mp_clear.c",
			"mp_clear_multi.c",
			"mp_cmp.c",
			"mp_cmp_d.c",
			"mp_cmp_mag.c",
			"mp_cnt_lsb.c",
			"mp_copy.c",
			"mp_count_bits.c",
			"mp_cutoffs.c",
			"mp_div.c",
			"mp_div_2.c",
			"mp_div_2d.c",
			"mp_div_d.c",
			"mp_dr_is_modulus.c",
			"mp_dr_reduce.c",
			"mp_dr_setup.c",
			"mp_exch.c",
			"mp_exptmod.c",
			"mp_from_ubin.c",
			"mp_gcd.c",
			"mp_get_i32.c",
			"mp_get_l.c",
			"mp_get_mag_u32.c",
			"mp_get_mag_ul.c",
			"mp_grow.c",
			"mp_init.c",
			"mp_init_copy.c",
			"mp_init_multi.c",
			"mp_init_set.c",
			"mp_init_size.c",
			"mp_init_u32.c",
			"mp_invmod.c",
			"mp_is_square.c",
			"mp_kronecker.c",
			"mp_lcm.c",
			"mp_lshd.c",
			"mp_mod.c",
			"mp_mod_2d.c",
			"mp_montgomery_calc_normalization.c",
			"mp_montgomery_reduce.c",
			"mp_montgomery_setup.c",
			"mp_mul.c",
			"mp_mul_2.c",
			"mp_mul_2d.c",
			"mp_mul_d.c",
			"mp_mulmod.c",
			"mp_neg.c",
			"mp_prime_is_prime.c",
			"mp_prime_miller_rabin.c",
			"mp_prime_rabin_miller_trials.c",
			"mp_prime_strong_lucas_selfridge.c",
			"mp_rand.c",
			"mp_read_radix.c",
			"mp_reduce.c",
			"mp_reduce_2k.c",
			"mp_reduce_2k_l.c",
			"mp_reduce_2k_setup.c",
			"mp_reduce_2k_setup_l.c",
			"mp_reduce_is_2k.c",
			"mp_reduce_is_2k_l.c",
			"mp_reduce_setup.c",
			"mp_rshd.c",
			"mp_set.c",
			"mp_set_i32.c",
			"mp_set_u32.c",
			"mp_sqrmod.c",
			"mp_sqrt.c",
			"mp_sqrtmod_prime.c",
			"mp_sub.c",
			"mp_sub_d.c",
			"mp_submod.c",
			"mp_to_radix.c",
			"mp_to_ubin.c",
			"mp_ubin_size.c",
			"mp_zero.c",
			"s_mp_add.c",
			"s_mp_copy_digs.c",
			"s_mp_div_3.c",
			"s_mp_div_recursive.c",
			"s_mp_div_school.c",
			"s_mp_div_small.c",
			"s_mp_exptmod.c",
			"s_mp_exptmod_fast.c",
			"s_mp_get_bit.c",
			"s_mp_invmod.c",
			"s_mp_invmod_odd.c",
			"s_mp_montgomery_reduce_comba.c",
			"s_mp_mul.c",
			"s_mp_mul_balance.c",
			"s_mp_mul_comba.c",
			"s_mp_mul_high.c",
			"s_mp_mul_high_comba.c",
			"s_mp_mul_karatsuba.c",
			"s_mp_mul_toom.c",
			"s_mp_prime_is_divisible.c",
			"s_mp_prime_tab.c",
			"s_mp_radix_map.c",
			"s_mp_rand_platform.c",
			"s_mp_rand_source.c",
			"s_mp_sqr.c",
			"s_mp_sqr_comba.c",
			"s_mp_sqr_karatsuba.c",
			"s_mp_sqr_toom.c",
			"s_mp_sub.c",
			"s_mp_zero_buf.c",
			"s_mp_zero_digs.c",
		}

		files {
			path.join(folder, "libtommath/*.h")
		}
		for _, source in ipairs(sources) do
			files { path.join(folder, "libtommath", source) }
		end
		
		self:include(includes)

		-- Disable warnings. They do not have any value to us since it is not our code.
		warnings "off"
end
